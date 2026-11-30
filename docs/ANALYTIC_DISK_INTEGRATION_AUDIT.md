# Analytic disk integration audit

Status: source-level design review. No Scene Render integration exists yet, and no GPU/image test has been run.

## 1. Why one midpoint per annulus interval is not enough

The current helper finds up to two exact intervals inside the cylindrical annulus. The prototype design then proposes evaluating radial density and scale height once at each whole-interval midpoint and applying the exact vertical Gaussian integral over that interval.

That is a useful first approximation, but it is not generally accurate for a long chord across the disk. In the current legacy shader, `diskHeat(r)` is

```glsl
(pow(RIN / r, 2.2) * 3.2 + 0.15) * sqrt(max(0.05, 1.0 - 1.0 / r))
```

With `RIN=2.9` and `uDiskOut=10.8`, its value is approximately 2.712 at the inner edge and 0.312 at the outer edge, a ratio of about 8.70. `diskTint()` also changes from hot to mid to outer colors across the annulus, and both density edge profiles and procedural noise vary with radius/azimuth.

A single midpoint can therefore apply the wrong emissivity, source color and optical depth to a substantial part of a chord. The vertical Gaussian may be integrated exactly while the full disk column remains inaccurate because its radial coefficients were frozen over too long a segment.

## 2. Recommended bounded integration

Keep the analytic annulus intersections; do not restore an adaptive or fixed-distance runtime raymarch.

Instead, split each returned annulus interval into a small, bounded number of ordered subsegments. For each subsegment:

1. Evaluate radius, azimuth, rotating procedural density, local scale height, tint, temperature and beaming at the subsegment midpoint.
2. Apply `gargGaussianColumnDensity()` over that subsegment, using its local density and scale height. This retains the exact vertical Gaussian integral for the locally constant coefficients.
3. Convert the resulting column to optical depth `tau_i = kappa * column_i`.
4. Accumulate in front-to-back order: `alpha_i = 1 - exp(-tau_i)`, `L += T * S_i * alpha_i`, `T *= exp(-tau_i)`.

An independent CPU spot-check illustrates the radial error. For a diameter-crossing ray in the disk plane, use only the smooth radial envelope `D(r) = diskHeat(r) * vedge(r)` from the legacy shader (omit animated noise), over `RIN=2.9` to `uDiskOut=10.8`. A high-resolution trapezoidal reference gives an unnormalized profile integral of approximately `10.33069`. One midpoint per entire annulus interval gives about 10.9% relative error; 16 uniform midpoint subsegments give about 1.02%, and 32 give about 0.154%.

A better low-order option for the smooth radial envelope is to split at existing profile boundaries before quadrature: `RIN`, `RIN+0.45`, the `diskTint` transition `RIN+0.35*(uDiskOut-RIN)`, the outer taper start `0.62*uDiskOut`, and `uDiskOut`. On the resulting radial bands, 2-point Gauss-Legendre per band gave about 0.0051% relative error in the same diameter-ray spot-check. This indicates that boundary-aware radial bands can be cheaper and more accurate than uniform midpoint subdivision for the smooth radial profile.

## 3. Coupled radial/vertical CPU reference

A second CPU reference now exercises the current piecewise-constant-coefficient idea with the exact vertical erf integral. For each annulus interval, split the path at the radial profile boundaries and at the Euclidean radial closest point. Within every resulting radial band, subdivide into a fixed number of equal pieces; evaluate `D(r)` and `H(r)` at each midpoint and integrate the vertical Gaussian analytically over that piece.

Using the smooth legacy radial envelope `D(r)=diskHeat(r)*vedge(r)` and `H(r)=0.10+0.035r`, four synthetic ray directions were compared against direct high-resolution Simpson integration. With four midpoint pieces per radial band, relative column errors were:

| Ray case | Relative error |
|---|---:|
| Slightly grazing, `d_y≈-0.025` | 0.1252% |
| Moderately oblique, `d_y≈-0.080` | 0.3435% |
| Near-vertical, fixed radius | effectively 0% |
| Off-axis tangent chord, `d_y≈-0.040` | 0.1535% |

Two pieces per band reached up to about 1.50% error on the moderate-oblique case; eight pieces per band reduced the maximum across these cases to about 0.084%. A regression test for the four-piece / 0.5%-tolerance candidate is included in `tools/tests/test_analytic_disk_math.py`.

This gives a usable correctness baseline for the smooth profile, not a final GPU setting. The worst-case geometry can produce up to eight radial-band pieces on a straight ray leg; four subpieces per band would then mean up to 32 analytic column evaluations per leg, potentially 64 across both broken-ray legs. The actual count depends on which annulus/radial boundaries the path crosses. Benchmark and optimize before adopting this count in the fragment shader.

Animated `pnoise`/`pfbm` variation is still omitted from these CPU profiles. It may need more samples or a separate lower-frequency representation, and must be included in the eventual convergence and image tests.
## 4. Gaussian-coordinate quadrature candidate

The CPU reference now includes a lower-cost deterministic alternative for the **smooth volumetric core**. It preserves analytic annulus/radial-boundary intersections and uses bounded quadrature only for the remaining variation in radial density and scale height.

1. Split each annulus interval at the existing radial profile boundaries and at the radial closest point.
2. Subdivide each radial band according to radial change (`ceil(Δr/2)`), clamped to 1–4 pieces.
3. For pieces with small vertical change (`|d_y| Δs < 0.5 H_ref`), use 3-point Gauss-Legendre directly in path distance.
4. For steep pieces, transform to `x = sqrt(1.4) y / H_ref`, clip to `[-4,4]`, split at `-2,0,2`, and use 3-point Gauss-Legendre on each nonempty subinterval. Correct for the actual local scale height at each node.
5. For a truly vertical path (`|d_xz|≈0`), radial density and height are constant along the path; use the exact erf column integral instead.

The Gaussian-coordinate transform concentrates samples where the vertical profile contributes most. It avoids spending nodes along long path sections many scale heights above/below the disk. Its loops have fixed small bounds; it is not the previous gravity/volume raymarch.

### Smooth-profile results

Independent CPU comparisons against high-resolution Simpson references gave:

- Seven representative rays: maximum relative column error about 0.372%.
- Sixty deterministic camera-like rays: maximum about 0.067%, mean about 0.012%.
- Maximum observed density evaluations: 42 on those 60 cases.
- The checked-in test uses a fixed seed and 24 camera-like samples, enforces <0.1% error for the cases with non-negligible columns, and caps observed evaluations at 48. A separate set of representative rays has a 0.5% tolerance.

These figures are CPU reference results for a smooth radial envelope, not GPU timings or a proof of a global worst-case bound. Keep the sample-count assertions and add more adversarial rays before selecting the shader loop budget. The checked-in Python suite has not been executed for this revision.

### Procedural-detail limitation

The same bounded core quadrature does **not** resolve the original high-frequency animated `pnoise`/`pfbm` disk pattern. A CPU comparison at a representative phase produced errors above 1.5% (several tested rays were in the 1–5% range). Increasing the core integration cost to chase that noise would undermine the fixed low-cost design and can create unstable temporal sampling.

Keep the volumetric core density smooth and band-limited. Treat high-frequency grooves, turbulent filaments, arcs, holographic sweep and meteors as separate thin/surface overlays, or replace them with a deliberately low-frequency density field and validate its temporal behavior separately. Do not claim that matching the smooth density column also reproduces the full `diskSample()` appearance.

### What this candidate still does not validate

- It integrates column density only. It does not yet validate the coupled source radiance `j`, extinction `κ`, Doppler/beaming color, or front-to-back radiance accumulation. The GPU implementation must evaluate the source function at the same quadrature nodes and weights, or derive a consistent piecewise-constant source/extinction model. Do not compute a column and then reuse `diskSample().rgb` as if it were a calibrated source function.
- It uses a reference scale height to define the transformed coordinate, then corrects for local `H(r)` at the nodes. More adversarial tests are needed around sharp H variation and the clipping boundary.
- It omits animated procedural overlays from the core error test by design.
- The independent reference uses double-precision Python math; GLSL `float32` must be checked for underflow, overflow, cancellation and threshold behavior.
This result does **not** validate the animated `pnoise`/`pfbm` density field or oblique rays. It is also only a radial-envelope quadrature result: two-point Gauss-Legendre is not a drop-in replacement for `gargGaussianColumnDensity()`, whose erf integral assumes piecewise-constant density and scale height. The combined algorithm must preserve the vertical Gaussian treatment while accounting for changing radial coefficients. Those requirements need separate CPU convergence cases (radial, grazing, near-vertical, and both sides of the annulus). If band boundaries are used in GLSL, find their intersections analytically and preserve front-to-back order; do not introduce a data-dependent unbounded loop.

Start with a CPU reference test that compares candidate fixed schemes (uniform 2/4/8/16 subdivisions and boundary-aware two-point quadrature) against a high-resolution numerical reference over representative radial, grazing and near-vertical rays. Select the smallest bounded scheme that meets the chosen radiance/optical-depth tolerance. Do not pick a subdivision count from visual intuition alone.

The number of annulus intervals is already bounded at two per straight ray leg. The subsegment/quadrature count must also have a strict small upper bound, so per-pixel cost remains predictable. This is bounded analytic/quadrature integration, not the old `uSteps` gravity/volume raymarch.

## 5. Avoid double-counting the disk

The legacy main loop renders the disk in two distinct ways:

- A volumetric branch inside the raymarch loop (`uThick > 0.01`) adds emission and extinction along each step.
- A separate mid-plane crossing calls `diskSample(hp, ro, genv, gseg)`, adds `ds.rgb`, and attenuates by `1-ds.a`.

The active material sets `uThick=0.01`, so the strict `> 0.01` volumetric branch is disabled; the visible core disk comes from `diskSample()` at the plane crossing. The user's decision was to keep the old volume branch disabled because it produced artifacts.

When the analytic 3D core is introduced, do not keep both the full analytic volume and the old full `diskSample()` core crossing. That would render the same core twice and make opacity/emission depend on whether the bent path crosses the mid-plane. Split the old surface routine into reusable pieces:

- **Core material fields:** radial/azimuthal density pattern, heat, tint, beaming and any local emissivity needed by the volume model.
- **Separate overlays:** meteors, arc accents, holographic sweep and glitch-only decorations, if they are still wanted as thin/surface effects.

Use one representation for the core disk. Preserve the decorative overlays separately only when they are not duplicated by the volume source.

## 6. Source-function caution

`diskSample()` returns an RGB contribution and a separate alpha, but its RGB is not a plain unpremultiplied surface color: several emission terms are already scaled by density, while arcs and meteor contributions have their own scaling. Do not blindly pass `ds.rgb` as the source function `S` to `gargIntegratedDiskRadiance()`.

The old disabled volume branch also has its own relation between emission and extinction (`col += em * dt * trans * 1.5`; `trans *= exp(-vdens * dt * 2.0)`). If reusing that appearance, derive the local source function from the emission/extinction coefficients explicitly. If reusing `diskSample()` instead, define a consistent mapping from its surface contribution/alpha to a volumetric emissivity/extinction pair and validate the normal-incidence match. Treat this as a deliberate material calibration, not an incidental shader translation.

`gargIntegratedDiskRadiance(sourceRadiance, opacity)` only multiplies its arguments; it does not carry transmittance between subsegments. The Scene Render caller must own and update `T` across every ordered interval and both bent-ray legs.

## 7. Scale-height decision

The old volume helper used `H = (0.10 + r * 0.035) * uThick`. With the current `uThick=0.01`, this is only about 0.002–0.005 scene units across the disk and that branch is disabled anyway. Do not copy that effective value into the new analytic disk.

Keep the new scale height independent of `uThick`. Use the old expression only as a shape reference (`H0 + H1*r`), then calibrate new `H0`, `H1` and opacity against controlled renders. The analytic integration should not inherit the old threshold or old ray-step behavior.

## 8. Next implementation order

1. Review and accept the scene-compatible mass/LUT correction in `docs/ANALYTIC_LENSING_COORDINATE_AUDIT.md`.
2. Refine the Gaussian-coordinate CPU column reference: adversarial ray corpus, procedural-noise isolation, float32 error checks and a documented worst-case sample bound.
3. Split the legacy `diskSample()` into smooth core density/material fields and optional thin overlays. Keep the old core plane-crossing sample from double-counting the new volume core.
4. Define a consistent emission/extinction/source-function model. Use the same quadrature nodes for optical depth and source radiance, and carry one transmittance value across both ordered broken-ray legs.
5. Only then port the bounded candidate into the Vulkan GLSL 450 Scene Render shader and run shader/compiler validation.
6. Compare normal-incidence opacity/radiance, long radial chords, grazing rays, near/far-side disk images and temporal overlay stability before changing the reference path.
Do not restore the old disk volume branch.
