# Project Writeup

Danny Youstra (dpy87) and Noah Schell (nts645)

## Project Overview

We decided to convert our code from the Ray Tracer project, which we wrote together, into a Path Tracer. We setup our project in a phase-based system, drawing on features discussed in lecture and outlined in the *Physically Based Rendering* (https://www.pbrt.org/) textbook.

The Phases are as follows:
### Phase 0:Engine Prep

- **HDR Accumulation Buffer** We created infrastructure to maintain a buffer of `dvec3` per pixel to acumulate the path-traced radiance and divide at the end. 

### Phase 1: Rendering Equation & Sampling Math

- **The rendering equation** drives the whole pipeline. At a surface point $p$ with outgoing direction $\omega_o$:
$$L_o(p, \omega_o) = L_e(p, \omega_o) + \int_{\mathcal{H}^2} f(p, \omega_o, \omega_i)\, L_i(p, \omega_i)\, |\cos\theta_i|\, d\omega_i$$

This represents all of the possible different angles and directions that light can leave a surface at the point of intersection. We're integrating over all the possible directions that light travels after hitting the point. This naturally brings up two key parts of our path tracer:

  - **Monte Carlo estimator.** We replace the integral with an expectation over $N$ samples drawn from a pdf $p(\omega_i)$:
$$L_o \approx \frac{1}{N}\sum_{k=1}^N \frac{f(\omega_o, \omega_i^{(k)})\, L_i(\omega_i^{(k)})\, |\cos\theta_i^{(k)}|}{p(\omega_i^{(k)})}$$

We use a Monte Carlo estimator (instead of a Reimann-sum-like regular interval estimator, for reasons discussed in lecture) to measure the different amount of light scattered at random points across the hemisphere.

  - **BxDF abstraction** (`bsdf.h`). Every material exposes `f(wo, wi)` (BRDF value), `sample_f(wo, u)` (importance-sampled $\omega_i$, pdf, throughput), and `pdf(wi, wo)`. All directions live in a local shading frame where the normal is $(0,0,1)$, so $\cos\theta$ collapses to $\omega.z$.

- **Lambertian BRDF.** The constant-over-hemisphere diffuse model:
$$f_r(\omega_o, \omega_i) = \frac{\rho}{\pi}$$
where $\rho \in [0,1]^3$ is the diffuse reflectance.

Using Malley's method — sample a unit disk uniformly via $(r,\phi) = (\sqrt{u_1},\ 2\pi u_2)$, then project up:
$$\omega_i = \big(\sqrt{u_1}\cos\phi,\ \sqrt{u_1}\sin\phi,\ \sqrt{1-u_1}\big),\qquad p(\omega_i) = \frac{\cos\theta_i}{\pi}$$
Plugging this pdf into the estimator with the Lambertian $f$ collapses the per-sample contribution to $L_i \cdot \rho$ — the $\cos\theta$ and $\pi$ cancel exactly.

- **Single canonical RNG** (`Sampling::rand1` / `rand2`). One thread-local Mersenne Twister stream feeds Russian roulette, lobe selection, light selection, and AA subpixel jitter — keeps results reproducible per-thread and leaves room for stratified / Sobol sampling later.

### Phase 2: Path Tracing Core

These are the core phases, after which our renderer becomes a true Path Tracer. We set this as our bare minimum. The path tracer is a for loop, not a recursion, and each iteration handles a bounce. The loop tracks the accumulated radiance, ray, beta, bounces, and a few bookkeeping items. At each iteration, we check for intersection, accumulate emission, BSDF sample for next direction, update beta, and spawn the next ray. The loop ends when we hit a light, miss, or reach max depth or Russian roulette. 

### Phase 3: Quality: Direct Lighting, Importance Sampling, Russian Roulette

We added Next-Event Estimation to directly sample point/directional lights. We used MIS to combine the NEE/BSDF samples with a power heuristic. We added russian roulette after a few bounces to keep the loop unbiased without capping depth too aggressively.

### Phase 4: Deliverables: Custom Scenes.

We created a handful of custom scenes to highlight the capabilities of our path tracer. We have scenes that show off a variety of unique BRDFs, a hint of caustics, and a lot of indirect lighting, color bleeding, and soft shadows. Please see the precomputed scenes in `rendered_scenes` for the results.

### Phase 5: Denoising

Even with high spp, noise was all over our images. We implemented a joint bilateral filter using albedo + normal + world position AOVs. Each pixel's neighbors contribution is weighted by the product of four Gaussians depending on these factors to determine the blending. We added world position to help reserve edges between objects that have similar normals and albedos. We also added Firefly clamping since it is simple. 

## Section 2 - Engineering

The general flow of the path tracer is as follows. The general I/O is very similar to that of the Ray Tracer project.

A scene file (.json or .ray, our custom scenes live in `scenes/theoscars`) gets parsed into a Scene that owns all geometry, lights, and camera. Once the `RayTracer` object is created, instead of calling `traceRay`, our old Whitted-style method, we call `pathTrace`. 

Path Trace recursion is actually just a single for loop, with each iteration being one single bounce of one path. Every bounce hit calls `BxDF::sample_f`, and depending on the material that got hit, a type of BSDF from `BxDF.h` will return a random direction, according to that material's distribution. The loop then just follows that ray until it dies, recursively.

We track the path's running throughoput in a `dvec3 beta` that starts at 1 and gets multiplied by `f * |cos θ| / pdf` after every bounce. Whenever we hit an *emissive* surface, we add `beta * Le` to the pixel's accumulated radiance. This is the only concrete "shading the path tracer does, now that the Phong Illumination equation has been ripped out, along with `Material::shade` from the Ray Tracer. the only lighting that truly comes in is from random bounces into emissive geometry and lights. 

We also do Next-Event Estimation to directly sample point and directional lights to allow old scenes to work, as without it, BRDF sampling would never randomly hit them. We do this in addition to the indirect bounce, by explicitly sampling one (or more) lights, send a shadow ray, and adding `f * Le * cos(θ) / pdf_light` if the shadow ray is unoccluded. 

We use multiple importance sampling to combine the NEE and BSDF samples. This creates a nice weighting between the estimators using a power heuristic with exponent 2. 

To keep the loop unbiased without capping depth too aggressively, we use Russian Roulette after a few bounces. Essentially, there is an increasing probability after every bounce that the path will die. We represent this probability as `q = 1 - max(beta)` for any given round, and if it survives, we divide `beta` by `(1 - q)` to preserve the expected value. This lets bright paths run long while dim paths get culled cheaply.

Each pixel runs many independent paths, which we then accumulate and average together. `traceImage` loops `n_passes` times over the whole image (one sample per pixel per pass), so the GUI fills in noisy then refines to show the visual progression as samples per pixel increase. 

Subpixel positions come from a stratified k by k jitter grid so the samples cover the pixel evenly instead of clumping. Materials build their `BxDF` once per hit via `Material::createBxDF`, and we cache the tangent frame, world-to-local transformed `wo`, and the `BxDF` pointer in a `ShadingContext` struct so the NEE estimator and the BSDF sample share work instead of recomputing it.

Other engineering notes:

- **Local to world frames** (`Sampling::orthonormalBasis`). When in `Sampling.h`, we allow both local and world frame hemisphere sampling. We build a tangent basis around the shading normal using the branchless method from Duff et al. (Pixar) (*Building an Orthonormal Basis, Revisited*, 2017), which avoids the singularity at $n_z = -1$ per the paper.

- **Area Lights**. We support area lights (emissive squares) by sampling uniformly on the square and sending shadow rays, but we first must convert from the sampled point to solid angle measure for the estimator. This was a tricky piece of math, but we found the conversion and implemented it correctly. 