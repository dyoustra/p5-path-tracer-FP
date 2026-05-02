## Names
Noah Schell (nts645) and Danny Youstra (dpy87).

We created a path tracer for our final project.

Please see "report.pdf" for more details on our implementation and results.

We built off of the p1 (Ray Tracing) repository.

## Extra Credit

Danny Youstra: I have, on my honor, completed the UT online course evaluation survey for this course.

Noah Schell: I have, on my honor, completed the UT online course evaluation survey for this course.

## Report

Our `report.pdf` is included, however the equations render better in the markdown file version of the report, which is also available
as `report.md`. 

## Build & Run

This project can be built and run the same way as the ray tracer project:

```
 mkdir -p ray/build && cd ray/build && cmake .. && make -j8
  ./ray/build/bin/ray <flags> <scene> output.png
```

A concrete example:

```
./ray/build/bin/ray -r 4 -w 512 -s 256 scenes/cornell_basic.json out.png
```

We also have included a `render_scene.sh` script that will render a scene at a power-of-2 sweep of SPP values:

```
./render_scene.sh -r 4 -m 1024 cornell_basic
# renders cornell_basic.json at 64, 128, 256, 512, 1024 spp
# outputs land in rendered_scenes/cornell_basic/
```

## Command-line flags

| Flag      | Meaning                                | Default     |
|-----------|----------------------------------------|-------------|
| `-r N`    | Max bounce depth                       | 0           |
| `-w N`    | Image width in pixels                  | 512         |
| `-s N`    | Samples per pixel                      | 16          |
| `-f X`    | Firefly clamp threshold (max radiance) | 50          |
| `-D`      | Disable joint bilateral denoise pass   | denoise on  |
| `-j FILE` | Render parameters from JSON config     | —           |
| `-c FILE` | Cubemap file (others auto-detected)    | —           |

## Features

Our path tracer is modeled on PBR-Book's *PathIntegrator* ("A Better Path Tracer"):

- **Iterative path tracing** with `(L, β, ray, bounces)` state, BSDF sampling, throughput accumulation
- **Next-Event Estimation** for analytic point/directional lights and emissive area lights
- **Multiple Importance Sampling** (power heuristic) combining BSDF and light strategies
- **Russian Roulette** path termination after warm-up bounces
- **`BxDF` class hierarchy**: Lambertian, Specular (mirror), Dielectric (Fresnel + refraction + TIR), and Rough Dielectric (microfacet glass)
- **Square-only diffuse area lights** with proper `sampleLi` / `pdfLi` for unbiased MIS
- **HDR film** with progressive multi-sample averaging and Reinhard / ACES tone mapping
- **Stratified pixel sampling** (k×k jittered grid per pixel)
- **Firefly clamping** to suppress high-variance outliers
- **Joint bilateral denoiser** with albedo + normal + world-position AOVs as edge guides
- **Threaded tile-based rendering** with progressive display in the GUI
- BVH acceleration (inherited from p1)

## Important files

| File                          | What's in it |
|-------------------------------|--------------|
| `ray/src/RayTracer.cpp`       | `pathTrace` iterative integrator, `sampleDirect` (NEE+MIS), `traceOneSample` (one stratified sample per pass), worker loop |
| `ray/src/film.cpp`            | HDR accumulator, tone mapping (Reinhard / ACES), joint bilateral denoiser, AOV plumbing, debug AOV PNG dump |
| `ray/src/sampling.cpp`        | Thread-local RNG, hemisphere sampling helpers, orthonormal basis builder |
| `ray/src/scene/bsdf.h`        | `BxDF` base class + concrete BSDFs (Lambertian, Specular, Dielectric, RoughDielectric); `BSDFSample` struct |
| `ray/src/scene/light.cpp`     | `LightSample`, NEE for delta lights, `DiffuseAreaLight` (uniform-area sampling, solid-angle pdf, visibility) |
| `ray/src/scene/material.cpp`  | `Material::createBxDF` factory; legacy `shade()` kept for Whitted compatibility |
| `ray/src/ui/TraceUI.h`        | All render settings (depth, SPP, RR, firefly clamp, denoise sigmas, etc.) |

(Plus headers and minor edits to UI files.)

## Rendered scenes

Please refer also to our precomputed renderings in the `rendered_scenes/` folder, as the path tracer may be slow for some scenes and configurations. The directory is organized as A/B comparisons:

- `<scene>/` or `<scene>_denoise/` — path traced with the denoise pass enabled
- `<scene>_raw/` — same scene without denoise (for comparing what the denoiser does)
- `<scene>_denoise_w_position/` — denoise with the position AOV added as a third bilateral guide (preserves sharp edges between geometry at different depths, e.g. boxes against walls)

## Limitations

- Caustics are noisy. We did not implement photon mapping, though that would be a great future extension. 
- Area lights are square only. This is less of a technical barrier and more of a convience/time constraint for us.

