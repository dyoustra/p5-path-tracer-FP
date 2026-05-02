# Project Writeup

Danny Youstra (dpy87) and Noah Schell (nts645)

## Project Overview

*Briefly describe the goals of the project you worked on, and how the key algorithms and components work. Provide any mathematical derivations or equations needed to understand how your project's solution works.*

We decided to convert our code from the Ray Tracer project, which we wrote together, into a Path Tracer. We setup our project in a phase-based system, drawing on features discussed in lecture and outlined in the *Physically Based Rendering* textbook.

The Phases are as follows:
### Phase 0:Engine Prep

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

These are the core phases, after which our renderer becomes a true Path Tracer. We set this as our bare minimum. The following phases help show the capabilities of a path-traced renderer over a generic Whitted-style Ray Tracer, and help increase the quality and performance of our Path Tracer.
### Phase 3: Quality: Direct Lighting, Importance Sampling


### Phase 4: Deliverables: Custom Scenes.


### Phase 5 (Time Permitting): WOW features.
Bidirectional PT, Photon Mapping, Caustics, Radiosity.


## Section 2 - Engineering

The general flow of the path tracer is as follows. The general I/O is very similar to that of the Ray Tracer project.

A scene file (.json or .ray, our custom scenes live in `scenes/theoscars`) gets parsed into a Scene that owns all geometry, lights, and camera. The `RayTracer` object then spins up a number of worker threads, default 32, which each own their own tile of the greater picture being rendered. They pull these pixel indices off a shared atomic counder `TODO: the atomic counter in RayTracer.h` and call `trace(x, y)`, generating the camera ray for that pixel.

Other engineering notes:

- **Local to world frames** (`Sampling::orthonormalBasis`). When in `Sampling.h`, we allow both local and world frame hemisphere sampling. We build a tangent basis around the shading normal using the branchless method from Duff et al. (Pixar) (*Building an Orthonormal Basis, Revisited*, 2017), which avoids the singularity at $n_z = -1$ per the paper.
