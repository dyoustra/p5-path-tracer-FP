# Monte Carlo Path Tracer (PBR-Book "Better Path Tracer" structure)

## Context

The Whitted ray tracer in `ray/src/` already has the scaffolding for path tracing — `Film` accumulates HDR samples and averages them, `Sampling::sampleCosineHemisphere` exists, `Material` carries `ke`/`kd`/`kr`/`kt`, BVH and threading already work. What's missing is the integrator and a proper BRDF/Light sampling abstraction.

Goal: a Monte Carlo path tracer modeled on PBR-Book's `PathIntegrator` ("A Better Path Tracer") with a **true BRDF abstraction**, **stratified pixel sampling**, **area lights**, and **MIS**. RR, `specularBounce`/`etaScale`/`pdf_b` state, and `Le` accumulation gating come along for the ride. Lambertian-only BRDF and Square-only area lights are accepted simplifications.

References:
- [PBR-Book — A Simple Path Tracer](https://pbr-book.org/4ed/Light_Transport_I_Surface_Reflection/A_Simple_Path_Tracer)
- [PBR-Book — A Better Path Tracer](https://pbr-book.org/4ed/Light_Transport_I_Surface_Reflection/A_Better_Path_Tracer)

Tier-0 mandatory items covered: #1 HDR (already exists, reused), #3 cosine hemisphere (already exists, reused), **#4 BRDF abstraction (new)**, #5 indirect bounce loop, #6 SPP loop, #7 Russian Roulette. Tier-1 covered: #2 threading (existing tile pool), **#8 stratified pixel sampling (new)**, #9 NEE, **#10 area lights (new — Square only)**, **#11 MIS (new)**.

---

## Approach

### 1. BRDF abstraction in `Material` (#4)

Add a small `BSDFSample` struct and three new methods on `Material`. Leave `Material::shade()` untouched so Whitted mode stays bit-identical.

```cpp
struct BSDFSample {
  glm::dvec3 wi;          // sampled incoming direction (world space)
  glm::dvec3 f;           // BRDF value f(wo, wi)
  double pdf;             // pdf in solid angle
  bool isSpecular;        // skip MIS / NEE if true
  double eta = 1.0;       // for refraction (Phase-2 hook)
};

class Material {
  // ... existing ...
  glm::dvec3 f(const isect& i, const glm::dvec3& wo, const glm::dvec3& wi) const;
  BSDFSample sample_f(const isect& i, const glm::dvec3& wo, const glm::dvec2& u) const;
  double     pdf(const isect& i, const glm::dvec3& wo, const glm::dvec3& wi) const;
};
```

Phase-1 implementation = pure Lambertian:
- `f(i, wo, wi) = (dot(N, wi) > 0) ? kd(i) / π : 0`
- `sample_f(i, wo, u)`: `wi = sampleCosineHemisphereLocal(u, pdf)` transformed to world frame using same orthonormal basis builder as `sampling.cpp`. Returns `f = kd/π`, `pdf = cos/π`, `isSpecular = false`.
- `pdf(i, wo, wi) = (dot(N, wi) > 0) ? dot(N, wi) / π : 0`

Specular kr/kt lobes are deferred but the abstraction is shaped for them: `sample_f` could later choose between {diffuse, mirror, refract} weighted by max-RGB and set `isSpecular=true` / `eta=index_ratio` accordingly.

### 2. Light interface refactor (#9 + #10 prep)

Add a `LightSample` struct and three new virtual methods on `Light`. Keep `getDirection`/`getColor`/`distanceAttenuation`/`shadowAttenuation` intact for Whitted.

```cpp
struct LightSample {
  glm::dvec3 wi;          // direction from shading point to light
  glm::dvec3 Li;          // incident radiance (no visibility)
  double pdf;             // pdf in solid angle (∞ for delta lights, finite for area)
  glm::dvec3 p_light;     // sampled point on light (for shadow ray endpoint)
};

class Light : public SceneElement {
  // ... existing ...
  virtual LightSample sampleLi(const glm::dvec3& P, const glm::dvec2& u) const = 0;
  virtual double pdfLi(const glm::dvec3& P, const glm::dvec3& wi) const = 0;
  virtual bool isDelta() const = 0;
};
```

- `DirectionalLight`: `isDelta = true`, `pdf = 1` (caller skips MIS), `wi = -orientation`, `Li = color`, `p_light = P + LARGE * wi`.
- `PointLight`: `isDelta = true`, `pdf = 1`, `wi = normalize(position - P)`, `Li = color * distanceAttenuation(P)`, `p_light = position`.
- `DiffuseAreaLight` (new, see §3): `isDelta = false`, `pdf = pdf_area * d² / |cos(N_light, -wi)|`, `Li = m.ke()` at sampled point.

### 3. `DiffuseAreaLight` — emissive geometry as a samplable light (#10)

New file `ray/src/scene/areaLight.h/cpp`. Wraps a non-owning `SceneObject*` whose Material has nonzero `ke`. Phase 1 supports `Square` only (flat quad in the object's local XY plane, area = 1 in object space, scaled by transform).

```cpp
class DiffuseAreaLight : public Light {
  const SceneObject* shape;
  // sampleLi: uniform sample on shape area, compute solid-angle pdf
  // pdfLi: from a direction wi, intersect the shape from P; if hit, pdf_w = d² / (|cos| * area)
  // Li(p_light, wo): m.ke() at p_light
};
```

For `Square`: uniform `(u, v) ∈ [-0.5, 0.5]²` in local frame, transform to world via the object's `transform` matrix. Area in world space precomputed at construction.

**Scene wiring** (`Scene::add(SceneObject*)` or end-of-load pass): walk objects; for each whose Material has `Emis() == true` and whose geometry is a `Square`, instantiate a `DiffuseAreaLight(obj)` and `addLight()`. Mark non-Square emissive geometry as "non-samplable emitter" — its emission still flows through BSDF paths (Le accumulation), just no NEE sampling.

### 4. `pathTrace(ray r, int maxDepth)` with MIS (#5, #7, #11)

```
L = 0, beta = (1,1,1)
specularBounce = true                        // first hit: count Le directly
etaScale = 1.0
pdf_b = 0                                    // BSDF pdf from previous bounce (for MIS)
prev_isect = null
prev_AreaLight = null                         // tracks if previous BSDF sample landed on a known area light

for bounces in 0..∞:
  hit = scene->intersect(r, isect)

  if !hit:
    // env miss: cubemap is not a samplable light yet, so no MIS for it
    if cubeMap:
      L += beta * cubemap(r)
    break

  m = isect.material
  N = isect.getN(); P = r.at(isect)
  wo = -r.d

  // ----- Le accumulation (with MIS gating) -----
  Le = m.ke(isect)
  if any(Le > 0):
    if bounces == 0 || specularBounce:
      // primary or specular: NEE could not have sampled this; full weight
      L += beta * Le
    else if isect.object is a samplable area light:
      // MIS-weight against NEE on this area light
      light_pdf = areaLight->pdfLi(prev_isect.P, r.d)
      w_b = powerHeuristic(1, pdf_b, 1, light_pdf)
      L += beta * Le * w_b
    else:
      // emissive geometry that's not samplable as a light: full weight
      L += beta * Le

  // ----- direct lighting via NEE (sample one random light) -----
  if !specularBounce && scene->lights() not empty:
    L += beta * sampleDirectMIS(scene, isect, wo)

  if bounces >= maxDepth: break

  // ----- Russian Roulette -----
  if bounces > rrStartDepth:
    q = max(0, 1 - max((beta * etaScale).rgb))
    if drand48() < q: break
    beta /= (1 - q)

  // ----- BSDF sample -----
  BSDFSample bs = m.sample_f(isect, wo, sample2D())
  if bs.pdf <= 0 || max(bs.f.rgb) == 0: break
  beta *= bs.f * |dot(N, bs.wi)| / bs.pdf    // for Lambertian-cos-weighted: collapses to kd
  pdf_b = bs.pdf
  specularBounce = bs.isSpecular
  if bs.isSpecular: etaScale *= bs.eta * bs.eta

  // ----- spawn next ray -----
  bounce = ray(P, bs.wi, beta, ray::VISIBILITY)
  bounce.epsilonOffset(bs.wi)
  prev_isect = isect
  r = bounce
  if max(beta.rgb) < 1e-12: break
return L
```

### 5. `sampleDirectMIS(scene, isect, wo)` — one-light + MIS

```
N = isect.N; P = r.at(isect); m = isect.material
N_lights = scene->lights().size()
if N_lights == 0: return 0
idx = floor(drand48() * N_lights)            // uniform light selection
light = scene->lights()[idx]
lightPmf = 1 / N_lights

LightSample ls = light->sampleLi(P, sample2D())
if ls.pdf <= 0 || max(ls.Li.rgb) == 0: return 0

wi = ls.wi
cosθ = max(0, dot(N, wi))
if cosθ == 0: return 0

f = m.f(isect, wo, wi)
if max(f.rgb) == 0: return 0

// visibility: shadow ray P -> ls.p_light (for area lights, exclude the light itself)
if occluded(P, ls.p_light, light->shape): return 0

estimator = f * ls.Li * cosθ / (lightPmf * ls.pdf)

if light->isDelta():
  return estimator                            // BSDF can't sample delta lights → MIS weight = 1
else:
  bsdf_pdf = m.pdf(isect, wo, wi)
  w_l = powerHeuristic(1, ls.pdf, 1, bsdf_pdf)
  return estimator * w_l
```

`powerHeuristic(nf, fpdf, ng, gpdf) = (nf*fpdf)² / ((nf*fpdf)² + (ng*gpdf)²)` — standard β=2 power heuristic.

For occlusion: reuse the existing visibility logic from `Light::shadowAttenuation` style (cast a ray to the light's sampled point, intersect against scene, ignore the area light's own geometry).

### 6. Stratified pixel sampling (#8)

Replace uniform `drand48()` jitter in `tracePixel` with a Latin-hypercube / NRooks scheme over `spp` samples. Simplest correct version: 1D stratified for `s ∈ [0, spp)` mapped to a 2D sample via square-grid stratification when `spp` is a perfect square; otherwise NRooks.

Phase-1 simplification: require `spp = k²` (or round up). Loop `s = 0..k²-1`, compute strata `(sx, sy) = (s % k, s / k)`, jitter `jx = (sx + drand48()) / k`, `jy = (sy + drand48()) / k`. Pixel coord `(i + jx, j + jy)`.

Future: full Owen-scrambled Sobol. Today: regular grid jitter is enough to give noticeable variance reduction at low SPP.

### 7. SPP loop in `tracePixel` (#6) + threading (#2)

```
glm::dvec3 RayTracer::tracePixel(int i, int j) {
  if (!sceneLoaded()) return 0;
  if (!traceUI->pathTrace()) {
    // Whitted path bit-identical
    double x = double(i)/buffer_width, y = double(j)/buffer_height;
    glm::dvec3 c = trace(x, y);
    film.addSample(i, j, c);
    return c;
  }
  int spp = traceUI->getSamplesPerPixel();
  int k   = ceil(sqrt(spp));
  glm::dvec3 acc(0);
  int n = 0;
  for (int sy = 0; sy < k; ++sy)
    for (int sx = 0; sx < k && n < spp; ++sx, ++n) {
      double jx = (sx + drand48()) / k;
      double jy = (sy + drand48()) / k;
      double x = (i + jx) / double(buffer_width);
      double y = (j + jy) / double(buffer_height);
      glm::dvec3 c = trace(x, y);
      film.addSample(i, j, c);
      acc += c;
    }
  return acc / double(spp);
}
```

Threading is **unchanged**: `workerLoop()` already steals tiles via `std::atomic<int> next_block`. The SPP loop runs *inside* a tile, so each thread runs a full SPP loop on its own pixels in parallel. No new synchronization needed.

### 8. Russian Roulette (#7)

In §4 above. `q = max(0, 1 - max(rrBeta))` where `rrBeta = beta * etaScale`, fires only after `bounces > rrStartDepth` (default 1, matching PBR-Book). RR replaces the existing adaptive-termination block — that block stays for Whitted but is dead code in PT mode (PT rays use `ray::VISIBILITY` and `traceRay`'s atten-threshold check is in `traceRay`, not `pathTrace`).

---

## Tradeoffs (explicitly accepted)

| Choice | Why | What suffers |
|---|---|---|
| Lambertian-only BSDF | Specular lobe + delta-spec sampling is meaningful work; abstraction shape ready | `kr` mirrors render diffuse, `kt` glass renders opaque |
| Square-only area lights | Trimesh/Sphere area sampling is more code; Square gives Cornell-box look | Emissive Spheres/Trimesh contribute via BSDF paths only (no NEE), → noisier |
| One-random-light + 1/pmf NEE | Textbook MIS structure; ready to add light-importance later | Higher variance than sum-over-all-lights for small N (typical scenes); usually fine at moderate spp |
| Stratified grid (no Sobol) | ~10 lines, gets most of the convergence win | Owen-scrambled Sobol would do better but is much more code |
| Drop ambient & Phong-specular in PT | They're Phong hacks, not physical | PT-mode darker than Whitted on scenes that lean on `ka` or `ks` highlights |
| 1/π Lambertian factor included | Physically correct | PT-mode darker than Whitted, which omits 1/π |
| No env-map importance sampling | Cubemap-on-miss only, no MIS for env | Bright HDRI → noisy primary directions |
| No regularization | Only useful for glossy lobes (none yet) | None in Phase 1 |

---

## Files to modify / add

### New files
- `ray/src/scene/areaLight.h/cpp` — `DiffuseAreaLight` and `LightSample` struct.
- `ray/src/mis.h` — `powerHeuristic` inline helper (or fold into pathTrace.cpp).

### `ray/src/scene/material.h/cpp`
- Add `BSDFSample` struct (in material.h).
- Add `Material::f(isect, wo, wi)`, `Material::sample_f(isect, wo, u)`, `Material::pdf(isect, wo, wi)`.
- `Material::shade()` unchanged.

### `ray/src/scene/light.h/cpp`
- Add `LightSample` struct.
- Add pure virtual `Light::sampleLi`, `Light::pdfLi`, `Light::isDelta`.
- Implement on `DirectionalLight` and `PointLight` (delta lights, returns pdf=1 with `isDelta()=true`).
- Existing `shadowAttenuation`/`getDirection`/etc. unchanged.

### `ray/src/scene/scene.h/cpp` (if needed)
- End-of-load pass (`Scene::buildAreaLights()` or in BVH-build) that scans `objects` for emissive `Square`s and adds `DiffuseAreaLight` wrappers to the lights vector.

### `ray/src/sampling.h/cpp`
- Reuse `sampleCosineHemisphereLocal` (already exists). Possibly add `sampleUniformSquare(u) -> dvec2` (trivial: returns u-0.5).

### `ray/src/RayTracer.h/cpp`
- Add `pathTrace(ray, int)` and `sampleDirectMIS(...)` private methods.
- Modify `trace()` to dispatch on `traceUI->pathTrace()`.
- Modify `tracePixel()` for stratified SPP loop in PT mode (Whitted path bit-identical).

### `ray/src/ui/TraceUI.h`
- Add `m_pathTrace` (default false), `m_samplesPerPixel` (default 16), `m_rrStartDepth` (default 1), with public getters/setters.

### Not modified
- `Material::shade` — Whitted compatibility.
- `Film` — already supports sample averaging via `addSample` + `develop`.
- Threading (`workerLoop`, `traceImage`) — already tile-parallel; PT inherits it.
- `GraphicalUI`, JSON config — flip via constructor or recompile; JSON wiring is a small follow-up.

---

## Critical files
- `ray/src/RayTracer.h`, `ray/src/RayTracer.cpp`
- `ray/src/scene/material.h`, `ray/src/scene/material.cpp`
- `ray/src/scene/light.h`, `ray/src/scene/light.cpp`
- `ray/src/scene/areaLight.h`, `ray/src/scene/areaLight.cpp` (new)
- `ray/src/scene/scene.cpp` (end-of-load pass)
- `ray/src/ui/TraceUI.h`
- `ray/src/sampling.h` (read-only reuse)
- `ray/src/SceneObjects/Square.h` (to compute world-space area)

## Existing code reused
- `Sampling::sampleCosineHemisphereLocal(u, pdf)` — `sampling.cpp:52`
- `ray::epsilonOffset(dir)` — `ray.h:54`
- `Light::shadowAttenuation`-style visibility — keep using same shadow-ray pattern in `sampleDirectMIS`
- `Film::addSample(i, j, color)` — accumulator already averages across samples
- `Scene::intersect`, `Scene::getAllLights`, BVH

---

## Verification

1. **Build** — `cd ray/build && make -j8`. No warnings on new code.
2. **Whitted regression** — render any existing `.ray` scene with default settings (PT off). Output must be byte-identical to a pre-change render.
3. **PT depth-0 sanity** — `m_pathTrace=true`, `m_nDepth=0`, `m_samplesPerPixel=1`. Direct lighting only via NEE on delta lights. Compared to Whitted depth-0: darker by `1/π`, no Phong specular, no ambient. Same shadow shapes.
4. **BRDF abstraction round-trip** — for Lambertian: `m.f(i, wo, wi) * cos / m.pdf(i, wo, wi)` should equal `m.kd(i)` exactly when `cos > 0`. Add a quick assert under `#ifdef DEBUG`.
5. **Stratified vs uniform sampling A/B** — render a scene at low SPP (e.g. 4 spp) twice: once with stratified jitter, once with uniform `drand48()` jitter. Stratified should have visibly less aliasing on smooth gradients (sky, walls).
6. **Indirect lighting / color bleeding** — Cornell-box-style scene with a `Square` emissive ceiling at `m_nDepth=4`, `m_samplesPerPixel=64`. Verify color-bleeding into corners; verify the area light's soft shadow.
7. **Area light NEE convergence** — render the Cornell scene with NEE-only (force-disable BSDF MIS branch by setting `w_l = 1`) vs MIS-enabled. MIS should be visibly less noisy near the area light, especially at glancing angles.
8. **RR no-bias** — render at high spp (256+) twice, once with RR active (`m_rrStartDepth=1`) and once disabled (`m_rrStartDepth=999`). Mean image difference should be within MC variance. RR-active should be wall-clock-faster at high `maxDepth`.
9. **Energy-conservation smoke test** — closed white room at depth=20 vs depth=4. Brightness must not blow up.
10. **Mirror/glass acceptance** — `kr` material renders diffuse-as-`kd` (known Phase-1 limitation, not a bug).

---

## Phase-2 hooks (the abstractions added now make these contained changes)

- **Specular reflection / refraction lobes** in `Material::sample_f` — pick lobe by max(kd)/max(kr)/max(kt), set `isSpecular=true`, set `eta` for refraction. `etaScale` already plumbed.
- **Sphere & Trimesh area lights** — implement `DiffuseAreaLight` wrappers + uniform area sampling for those shapes.
- **Env-map importance sampling** — add a `EnvironmentLight` wrapping the cubemap; integrates into `sampleDirectMIS`.
- **Microfacet BRDF + regularization** — `Material::sample_f` returns rough/glossy lobe; `Regularize()` doubles roughness on first non-specular bounce.
- **Better samplers** — replace `drand48()`-jittered grid with Owen-scrambled Sobol (`sample2D()` becomes a `Sampler::get2D()`).
- **JSON config** — implement `TraceUI::loadFromJson` stub for `pathTrace` / `samplesPerPixel` / `rrStartDepth`.
