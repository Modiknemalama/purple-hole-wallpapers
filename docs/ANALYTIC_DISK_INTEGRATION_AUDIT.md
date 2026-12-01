# Analytic disk integration audit

## Current implementation state — 2026-12-01 — updated after GPU benchmark

The analytic helpers are used by `scene/shaders/singularity/scene_analytic.frag`, and the feature branch has an opt-in diagnostic Scene→HDR RGBA16F→Post path. The RX 5600 XT timestamp benchmark generates GARG1DLT/GARG1DMT files, loads them through the native C++ readers and samples them in the diagnostic shader. A 12-variant sweep and a focused three-repeat retest completed under Synchronization Validation with zero reported errors/warnings; per-pass timings are recorded in `docs/VULKAN_BENCHMARKS.md`.

Important boundary: the older 30-second `test_vulkan_scene_probe.sh` smoke and the coarse `amdgpu_top` sample used synthetic LUT arrays. The newer timestamp runner uses generated benchmark-profile binary tables, not production default assets. Neither harness is the main application runtime.

Still open: background direction remapping, exact geodesic trajectory, GPU/CPU numerical equivalence for the actual fragment shader, adversarial error bounds, deterministic screenshot A/B, visual acceptance, production LUT/SceneState startup integration and complete main-application build/run. Keep the old volumetric raymarch as an A/B reference only; do not restore it for disk thickness.

> Sections below retain chronological engineering notes. Older “not yet” and pending statements describe their original checkpoint and are superseded by this current status.

Historical status before the timestamp benchmark: CPU-reference design plus an initial GLSL Scene Render implementation. The then-current 30-second RX 5600 XT smoke used synthetic LUTs (1805 FIFO presents, zero validation errors/warnings). The concurrent coarse `amdgpu_top` sample included startup and idle tail and was not a per-pass GPU measurement. Later timestamp sweep and focused retest results are recorded in `docs/VULKAN_BENCHMARKS.md`; production asset integration, background lens remapping, GPU/CPU numerical agreement and final image acceptance remain pending.

## Implementation checkpoint — 2026-12-01 — Initial analytic GLSL Scene core

The current feature branch now has an initial Scene Render entry point and connects it to the separate Post pass:

- `scene/shaders/singularity/scene_analytic.frag` builds camera rays from the fixed UBO, tests the critical boundary, samples the deflection LUT and uses the existing broken-ray approximation.
- `scene/shaders/singularity/analytic_disk_quadrature.glsl` ports the CPU Gaussian-coordinate design: analytic annulus/radial-band cuts, bounded 1–4 radial subdivisions, 3-point path quadrature for shallow segments, transformed Gaussian-coordinate quadrature for steep segments, and exact erf integration for a vertical path.
- Nodes are processed in increasing path distance for either sign of (d_y). The material LUT is sampled at every node for (K(r), S₀(r)). Legacy `beamF) and `diskTint) directional correction changes source radiance only.
- One (T) is carried continuously through all nodes, both annulus intervals and both straight legs of the broken ray.
- The bend at the Euclidean closest point remains an approximation, not an exact Schwarzschild geodesic.
- CI [#141](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46653455623) and full rerun [#148](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46655045123) compiled and SPIR-V validated `scene_analytic.frag`, `post_probe.frag` and the two-pass harness.
- The user ran the live smoke on the RX 5600 XT: two RGBA16F targets at 1056×594, matching frame-slot Post descriptors, `B8G8R8A8_UNORM`/FIFO swapchain, 604 presents in 10 s, zero recreations/resizes, and zero Synchronization Validation errors/warnings. This confirms the harness's Scene→HDR→Post execution on target hardware.
- The smoke still uses synthetic 16-texel LUTs. It does not prove the generated LUT values, CPU/GPU quadrature equivalence, production app integration or final image quality.
- Old high-frequency grooves, arcs, meteors, holographic sweep and other overlays are not part of this smooth core. Add these later as separate bounded layers; do not put high-frequency noise into every core quadrature node.

This checkpoint supersedes later historical statements in this audit that say the Scene Render entry point or LUT shader callsite does not exist yet.

## Target-GPU visual and performance findings — 2026-12-01

The first RX 5600 XT two-pass smoke exposed three independent reasons why the output does not resemble the intended lensing scene:

1. **Synthetic lens table.** `tests/vulkan_scene_probe_smoke.cpp` creates 16 deflection samples as `index * 0.001`, i.e. only 0–0.015 radians. The smoke does not load the generated `GARG1DLT` profile, so this run cannot validate realistic bending strength.
2. **Background is not remapped.** `scene_analytic.frag` calls `gargSceneBackground(rayDirection, phase)` even when `gargBuildBrokenRay()` has produced a deflected `outgoingDirection`. The latter currently affects the outgoing disk-integration leg, not the background lookup. The visible stars/nebula therefore remain on the unbent camera ray. Implement the asymptotic/background direction mapping and validate its sign with a coordinate test before visual tuning.
3. **Synthetic flat disk material.** The harness fills every material entry with the same `{K,S0.r,S0.g,S0.b}={0.25,0.12,0.20,0.35}`. This intentionally removes radial heat/color/opacity changes. The current smooth core also omits legacy grooves, turbulence, arcs, meteors and holographic effects. The photon-ring contribution is a Gaussian visual heuristic, not a full lensed higher-order image.

### Historical coarse device-activity sample; later per-pass timings recorded separately

The latest live run `tools/test_vulkan_scene_probe.sh --seconds 30 --output HDMI-A-0` presented 1805 frames over 30 seconds (~60.17 FPS) using FIFO. This is still refresh-paced rather than an uncapped throughput benchmark. Two Scene HDR images at 1056×594/RGBA16F occupy about 9.57 MiB combined; that allocation alone is not evidence of high VRAM pressure.

A concurrent `amdgpu_top --json -s 500 -n 72` monitor produced 72 samples over about 36 seconds: GFX average 6%, P95 12%, maximum 13%; Memory average 1.8%, P95 3%, maximum 4%. The monitor starts before the test and ends after the 30-second probe, so it includes compile/startup and idle-tail activity. These are coarse device-global activity counters, not per-process or per-pass timing, and they do not directly explain a different desktop task-manager percentage. Do not treat them as Scene or Post GPU milliseconds.

The likely shader cost centre is the fragment-stage quadrature: for each valid broken ray, both legs can test up to two annulus intervals; each interval is split into as many as 12 radial bands; each band can use up to four subdivisions; steep subdivisions can contain up to four transformed sections with three Gauss nodes each. Those are loop bounds, not an observed per-pixel node count. The shader also performs LUT sampling, radius/height evaluation and directional tint/beaming for each accepted node. Later timestamp benchmarks have now measured aggregate Scene and Post pass costs. They do not expose per-pixel hit/miss classes or actual quadrature-node counts; add instrumentation only if needed to explain Scene cost, and optimize against a CPU-reference error budget.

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

This four-piece erf model is retained as a simple reference implementation, not the current preferred GPU candidate. The Gaussian-coordinate method in the next section reduces the number of vertical-profile evaluations on the current smooth-profile test corpus.
## 4. Gaussian-coordinate quadrature candidate

The CPU reference now includes a lower-cost deterministic alternative for the **smooth volumetric core**. It preserves analytic annulus/radial-boundary intersections and uses bounded quadrature only for the remaining variation in radial density and scale height.

1. Split each annulus interval at the existing radial profile boundaries and at the radial closest point.
2. Subdivide each radial band according to radial change (`ceil(Δr/2)`), clamped to 1–4 pieces.
3. For pieces with small vertical change (`|d_y| Δs < 0.5 H_ref`), use 3-point Gauss-Legendre directly in path distance.
4. For steep pieces, transform to `x = sqrt(1.4) y / H_ref`, clip to `[-4,4]`, split at `-2,0,2`, and use 3-point Gauss-Legendre on each nonempty subinterval. Correct for the actual local scale height at each node.
5. For a truly vertical path (`|d_xz|≈0`), radial density and height are constant along the path; use the exact erf column integral instead.

The Gaussian-coordinate transform concentrates samples where the vertical profile contributes most. It avoids spending nodes along long path sections many scale heights above/below the disk. Its loops have fixed small bounds; it is not the previous gravity/volume raymarch.

The CPU implementation exposes `gaussian_coordinate_quadrature_nodes()`, which returns `(t, effective_weight, x, z, y, radius)` for every density evaluation. `gaussian_coordinate_disk_column()` is only a wrapper that sums `D_i * weight_i`. The node list is explicitly sorted by increasing path distance `t`, including the `d_y<0` transformed case. The same nodes and weights are intended to drive density, extinction and source-function evaluation in the eventual renderer; do not generate a second independent node set for radiance.

### Smooth-profile results

Independent CPU comparisons against high-resolution Simpson references gave:

- Seven representative rays rechecked after exposing the ordered-node API: maximum relative column error about 0.174%.
- A fixed-seed 24-ray camera-like corpus, with camera height correlated to pitch so rays actually intersect the disk near closest approach: 21 cases had non-negligible columns; maximum error was about 0.229%, mean about 0.051%.
- Maximum observed density evaluations: 45 in that 21-case corpus.
- The checked-in tests enforce <0.3% on the filtered camera-like corpus, <=48 nodes, and <0.5% on the representative-ray set. They also verify ordered nodes for both signs of `d_y`.
- Additional tests check exact-erf handling for a truly vertical path, monotonic node ordering for positive and negative `d_y`, positive quadrature weights, and front-to-back compositing order/transmittance.

These figures are CPU reference results for a smooth radial envelope, not GPU timings or a proof of a global worst-case bound. Keep the sample-count assertions and add more adversarial rays before selecting the shader loop budget. The first expanded baseline passed in GitHub Actions on code commit `7e0e10fae118527e0e599741f9f0bb70f85ef022`: 32 tests passed in 10.701 s. Later source changes added directional-source guards/tests, two-leg transfer tests, a CLI binary-writer smoke test, strict binary readers and GLSL transfer helpers. Latest run [#34](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46460343283) passed 46 Python tests in 17.917 s and also compiled the Vulkan 1.2 GLSL wrapper and validated its SPIR-V. This validates CPU references, binary format validation and GLSL compile-time structure only, not GPU timings, real Scene Render integration or a global worst-case quadrature bound.

### Procedural-detail limitation

The same bounded core quadrature does **not** resolve the original high-frequency animated `pnoise`/`pfbm` disk pattern. A CPU comparison at a representative phase produced errors above 1.5% (several tested rays were in the 1–5% range). Increasing the core integration cost to chase that noise would undermine the fixed low-cost design and can create unstable temporal sampling.

Keep the volumetric core density smooth and band-limited. Treat high-frequency grooves, turbulent filaments, arcs, holographic sweep and meteors as separate thin/surface overlays, or replace them with a deliberately low-frequency density field and validate its temporal behavior separately. Do not claim that matching the smooth density column also reproduces the full `diskSample()` appearance.

### What this candidate still does not validate

- It integrates column density only. It does not yet validate the coupled source radiance `j`, extinction `κ`, Doppler/beaming color, or front-to-back radiance accumulation. The GPU implementation must evaluate the source function at the same quadrature nodes and weights, or derive a consistent piecewise-constant source/extinction model. Do not compute a column and then reuse `diskSample().rgb` as if it were a calibrated source function.
- It uses a reference scale height to define the transformed coordinate, then corrects for local `H(r)` at the nodes. More adversarial tests are needed around sharp H variation and the clipping boundary.
- It omits animated procedural overlays from the core error test by design.
- The independent reference uses double-precision Python math; GLSL `float32` must be checked for underflow, overflow, cancellation and threshold behavior.
## 6. `diskSample()` material decomposition

The legacy surface routine can be split without treating all of its procedural effects as volumetric density:

| Existing expression | Role in the new renderer |
|---|---|
| `edge`, `diskHeat(r)`, radial `diskTint(r,0)` | Smooth radial core profile and temperature/color envelope |
| `toward`, `beamF(toward)`, directional tint offset | Core source-function direction/beaming term; preserve old line-of-sight behavior for the first A/B, then compare with local bent-ray direction |
| `swirl`, `grooves`, `density` | High-frequency surface texture. Do not feed the full animated field into the low-cost volumetric core quadrature |
| Cyan `pow(swirl,5)` highlight | Thin filament/emission overlay or a separately calibrated low-frequency emissivity term |
| `arcGlow` term | Thin animated arc overlay |
| `uHolo` sweep term | Thin holographic overlay |
| `genv` shear, density bands and chroma term | Transient glitch overlay; do not make it part of core extinction |
| 48-entry meteor loop | Sparse emissive streak/core overlay; no volumetric opacity |

The present material has `uColorMix=0.08`, `uSeed=7.3`, `uDir=1`, `uArcs=2`, `uMeteors=48`, `uHolo=0`, and `uThick=0.01`. The old volume branch is therefore disabled, while the plane-crossing `diskSample()` remains the visible core reference.

### Mean-field sampling result

A CPU replica of the current `pnoise`/`pfbm` density expression was sampled at 14 interior radii, 64 azimuths and 32 evenly spaced phases, with `genv=0`. The mean multiplicative factor after `edge` (`density/edge`) ranged from approximately 0.53 to 0.63; a global mean is close to 0.58. That means a smooth core like `D_core≈0.58*edge` is a reasonable **initial mean-density estimate**, not a visually validated replacement. The old instantaneous factor has a much wider angular/temporal distribution and belongs in the separate detail layer.

The offline generator added in `tools/generate_disk_material_lut.py` defaults to 128 radial samples, 128 azimuths and 64 evenly spaced phases. At `r=9`, increasing the phase count from 32 to 64 and angle count from 64 to 128 changes the effective `K` by about 1.6%; increasing from 128×64 to 128×128 changes it by about 0.12%. The generator deliberately uses the higher 128×64 default and keeps angle/phase sample counts in its binary header.

The mean normal-incidence alpha and mean core surface radiance are also strongly radial. For `toward=0`, selected samples from the same deterministic angular/phase average were:

| Radius | Mean alpha | `K(r)` | Base source `S₀` (RGB) |
|---:|---:|---:|---:|
| 3.2 | 0.908 | 7.497 | (0.430, 0.749, 1.419) |
| 5.0 | 0.947 | 7.145 | (0.280, 0.156, 0.644) |
| 8.0 | 0.881 | 3.733 | (0.085, 0.033, 0.186) |
| 9.0 | 0.498 | 1.109 | (0.052, 0.019, 0.113) |
| 10.0 | 0.124 | 0.196 | (0.036, 0.013, 0.079) |
| 10.5 | 0.019 | 0.027 | (0.032, 0.011, 0.069) |

This rules out a single constant opacity or source color across the annulus. It suggests an offline **radial material profile** generated by averaging the old core-only response over azimuth and phase. A compact 1D profile could store effective Gaussian extinction `K(r)` plus source RGB `S0(r)`; for the chosen scale height `H(r)`, define

\[
K(r)=\frac{-\ln(1-A_\perp(r))}{H(r)\sqrt{\pi/1.4}}.
\]

Then the smooth-core extinction density is `K(r)*exp(-1.4*y*y/(H(r)*H(r)))`. The same profile stores `S0(r)=L_surface_avg(r)/A_perp(r)`. This construction matches the old **mean** normal-incidence alpha and radiance by design; it does not preserve the old instantaneous noise pattern. At runtime, apply the directional beaming/tint correction separately, using a defined `toward` direction.

The `S0` values above include only the base `diskTint*density*heat*0.85` term; the old cyan `pow(swirl,5)` highlight is deliberately left for the thin detail overlay. The LUT does not bake in `arcGlow`, holographic sweep, glitch chroma or meteors.

A compact offline LUT can store four float channels per radial sample: `R=K(r)`, `G=S0.r`, `B=S0.g`, `A=S0.b`. `K` already includes the radial mean-density scale and extinction coefficient; runtime extinction is simply `K(r)*exp(-1.4*y*y/(H(r)*H(r)))`. The source LUT is sampled at the same quadrature radius. Directional beaming/tint can be applied as `beamF(toward) * diskTint(r,toward)/diskTint(r,0)` to the base core source, preserving the old first-term angular behavior without re-running `pnoise`/`pfbm` at each node. The current file payload is little-endian RGBA float32; `VK_FORMAT_R32G32B32A32_SFLOAT` is the direct upload candidate. `VK_FORMAT_R16G16B16A16_SFLOAT` is also possible after explicit float32-to-float16 conversion. Validate sampled-image format support on the target GPU before adoption.

The offline implementation is `tools/generate_disk_material_lut.py`. Its version-1 binary header is `<8sIIII8d>` (88 bytes): magic `GARG1DMT`, version, radial entry count, angle sample count, phase sample count, seed, color mix, inner/outer radii, scale-height base/slope, alpha scale and maximum alpha. The payload is four little-endian float32 channels per radial entry. With defaults (128 entries, 128 angles, 64 phases), the file is 2136 bytes. A CLI smoke test now invokes the real script with a reduced sample count, verifies parent-directory creation, decodes the header and checks the float32 payload. No generated LUT asset is committed yet.

`scene/shaders/singularity/analytic_disk.glsl` provides `gargSampleDiskMaterialLut()`, a manual `texelFetch` interpolator for `{K,S0.r,S0.g,S0.b}`. The new `scene_analytic.frag` includes it and actively samples the material LUT in the initial Scene shader. The current smoke still supplies synthetic arrays rather than decoding the generated production files.

The source-level material experiment is implemented by `tools/generate_disk_material_lut.py` and covered by `tools/tests/test_generate_disk_material_lut.py`. The tests verify normal-incidence reconstruction, deterministic averaging, radial interpolation, the binary serializer, float32 values near the dark outer edge, directional beaming/tint correction and the real CLI writer. The strict readers and CLI writer/reader path passed in GitHub Actions run [#34](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46460343283), which ran the full 46-test Python suite. No generated material asset has been committed, and the profile has not yet been compared with deterministic screenshots of the legacy shader.

### Direction used for Doppler/beaming

The legacy code uses `toward = dot(tang, normalize(ro-hp))`, a straight Euclidean vector from the sample to the camera. For the analytic bent ray, two meanings must not be conflated:

- **Visual parity mode:** keep the legacy `normalize(ro-hp)` term while comparing against the old surface reference.
- **Bent-ray local mode:** derive the photon direction toward the observer from the current ray leg. Since the ray is traced from the observer into the scene, this is opposite the local path tangent (`-segmentDirection`), after normalizing in the renderer's chosen local frame.

The latter is more consistent with the direction of a lensed photon, but it can visibly change the Doppler asymmetry. Treat it as a separate A/B choice after the geometry is stable; do not silently change it during shader API conversion.
## 7. Source-function calibration for a volume derived from the old surface

The offline profile already stores the calibrated pair `K(r)` and `S0(r)`. Do not re-derive a second density/opacity factor from a global mean `D_core` in the shader. For the vertical Gaussian

\[
g(r,y)=\exp(-1.4y^2/H(r)^2),
\]

the profile generator defines

\[
K(r)=\frac{-\ln(1-A_\perp(r))}{H(r)\sqrt{\pi/1.4}},
\qquad S_0(r)=\frac{L_{\mathrm{surface,avg}}(r)}{A_\perp(r)}.
\]

Here `A_perp(r)` is the azimuth/phase average of the **per-sample clamped surface alpha**, not `clamp(2.2*mean_density,0,0.95)`. `K` is effective extinction per unit path after removing the unit Gaussian column, and `S0` is the mean core source radiance. The normal-incidence optical depth is

\[
\tau_\perp(r)=K(r)H(r)\sqrt{\pi/1.4}=-\ln(1-A_\perp(r)).
\]

Thus a vertical pass through the complete Gaussian has emergent radiance

\[
L_\perp(r)=S_0(r)(1-e^{-\tau_\perp(r)})=L_{\mathrm{surface,avg}}(r).
\]

This equality is the LUT's calibration invariant and is covered by `test_normal_incidence_profile_reconstructs_mean_alpha_and_radiance()` plus the float32 payload round-trip checks. It is an averaged material match, not a physical derivation of the original artist-authored surface shader.

At each ordered quadrature node, the CPU transfer reference uses the effective Gaussian path weight `w_i` returned by `gaussian_coordinate_quadrature_nodes()` and samples the radial profile:

\[
\Delta\tau_i=K(r_i)w_i,
\qquad \Delta L_i=T_iS_0(r_i)(1-e^{-\Delta\tau_i}),
\qquad T_{i+1}=T_ie^{-\Delta\tau_i}.
\]

The node weight already integrates the vertical Gaussian shape; do not multiply by another `exp(-1.4*y*y/H*H)` in the transfer stage. The profile interpolator and the geometry quadrature must use the same radius convention.

Use one `T` across every node, every annulus interval, and both legs of the broken ray. Do not reset transmittance at the second leg. `tools/tests/test_analytic_disk_transfer.py` verifies vertical mean-surface reconstruction, opacity across both separated annulus intervals, optical-depth consistency when a path is reversed (both signs of `d_y`), and synthetic two-leg compositing with one shared transmittance.

**Important ordering detail:** for the steep-path transform `x=sqrt(1.4)y/H_ref`, ascending `x` maps to ascending path distance only when `d_y>0`. For `d_y<0`, the transformed quadrature nodes must be visited in reverse order when accumulating radiance. Column density alone is order-independent; emitted radiance is not. The node API sorts by increasing path distance `t` before returning.

Directional parity is now included in the CPU reference tests. The legacy base source at nonzero `toward` is multiplied by `beamF(toward) * diskTint(r,toward)/diskTint(r,0)`. The helper applies this only to `S0(r)`, not to extinction `K(r)`, and its tests cover negative, zero and positive dot products, exact identity at zero, non-finite/out-of-domain inputs and an unsafe denominator. Do not alter the stored mean profile itself.

## 8. Source-function caution

`diskSample()` returns an RGB contribution and a separate alpha, but its RGB is not a plain unpremultiplied surface color: several emission terms are already scaled by density, while arcs and meteor contributions have their own scaling. Do not blindly pass `ds.rgb` as the source function `S` to `gargIntegratedDiskRadiance()`.

The old disabled volume branch also has its own relation between emission and extinction (`col += em * dt * trans * 1.5`; `trans *= exp(-vdens * dt * 2.0)`). If reusing that appearance, derive the local source function from the emission/extinction coefficients explicitly. If reusing `diskSample()` instead, define a consistent mapping from its surface contribution/alpha to a volumetric emissivity/extinction pair and validate the normal-incidence match. Treat this as a deliberate material calibration, not an incidental shader translation.

`gargIntegratedDiskRadiance(sourceRadiance, opacity)` only multiplies its arguments; it does not carry transmittance between subsegments. The Scene Render caller must own and update `T` across every ordered interval and both bent-ray legs.

## 9. Scale-height decision

The old volume helper used `H = (0.10 + r * 0.035) * uThick`. With the current `uThick=0.01`, this is only about 0.002–0.005 scene units across the disk and that branch is disabled anyway. Do not copy that effective value into the new analytic disk.

Keep the new scale height independent of `uThick`. Use the old expression only as a shape reference (`H0 + H1*r`), then calibrate new `H0`, `H1` and opacity against controlled renders. The analytic integration should not inherit the old threshold or old ray-step behavior.

## 10. Next implementation order

1. Keep the scene-compatible mass/LUT correction in `docs/ANALYTIC_LENSING_COORDINATE_AUDIT.md`; the numerical table is still a fixed-radius, fixed-`uLens` approximation.
2. Compare the radial material profile against deterministic legacy-shader reference captures. Directional beaming/tint correction, channel guards and zero-direction identity are implemented and covered by CPU tests; still examine low-alpha behavior visually near the outer edge.
3. Split the legacy `diskSample()` into smooth core material and thin overlays. The generator averages the base core term; the old cyan swirl highlight, arcs, hologram, glitch chroma and meteors must remain separate and must not affect core extinction.
4. Extend the transfer reference with scene-derived nonuniform ray cases and compare actual near/far-side paths. CPU tests cover both signs of `d_y`, radial LUT sampling over ordered nodes, and synthetic first/second broken-ray legs while carrying one transmittance; these are not yet a geometric validation of a lens-bent path.
5. Use `docs/LUT_BINARY_FORMATS.md` and `tools/lut_binary.py` as the contract when writing the native C++ loader. Keep CPU validation before GPU allocation; reject malformed headers/payloads; verify runtime constants against the file metadata. Do this in the real native source tree, not as a disconnected replacement application.
6. Port LUT sampling and quadrature into the actual Vulkan GLSL 450 Scene Render. Connect descriptor layout, one-time image upload and resource lifetime; validate the actual fragment entry point, not just the include fixture.
7. Generate the production default assets only after their target asset path and loader are clear. Validate default generation time, binary sizes, header metadata and decoded samples; do not check in a generated binary without a clear runtime asset path.
8. Compare normal-incidence opacity/radiance, long radial chords, grazing rays, near/far-side disk images and temporal overlay stability before changing the reference path.
9. Only when the real Scene Render builds and runs, prepare the short RX 5600 XT hardware-validation procedure: Vulkan format support, validation layers, screenshot A/B, per-pass GPU timestamps and sustained frame pacing. Record those machine-specific results separately from GitHub CPU/compile CI.

Do not restore the old disk volume branch.

## 11. Directional source correction and two-leg transfer tests

The offline generator already contains `apply_directional_source(S0, r, toward)`. It applies the legacy base-material correction

`beamF(toward) * diskTint(r,toward) / diskTint(r,0)`

to the calibrated source function only; it does not change `K(r)` or optical depth. This was previously documented as pending, but the code existed without dedicated regression coverage. The helper now validates finite positive radius, finite RGB input, finite material parameters, and the physical dot-product domain `toward ∈ [-1,1]`. It rejects non-finite, non-positive or near-zero tint channels before division instead of allowing an unstable ratio to reach the renderer.

The material-LUT tests now check the correction against the explicit legacy formula at negative, zero and positive `toward`, verify that `toward=0` is exactly the identity, and exercise invalid dot products and the near-zero tint guard.

The transfer reference now accepts groups of ordered quadrature nodes, with a separate `toward` value for each ray leg. It keeps a single accumulated radiance and transmittance while moving from one group to the next. Added CPU regressions cover:

- Reversing the same geometric path, which changes the sign of `d_y`, preserves the integrated optical depth within a 0.3% tolerance, and keeps nodes sorted by increasing path distance in both directions.
- A synthetic two-leg broken ray with different directional source corrections on each leg. Its combined result must equal the first leg plus the second leg attenuated by the first leg's remaining transmittance.
- Directional source changes must not affect total optical depth or final transmittance.

These are CPU reference tests, not a validation of the actual lens-bent trajectory or GPU behavior. The transfer model still samples the radial profile at each quadrature-node radius and assumes the direction correction is constant within each straight ray leg. A small Vulkan 1.2 fragment wrapper now includes the shared GLSL file and exercises its public helpers; GitHub Actions compiles it with `glslangValidator` and validates the resulting module with `spirv-val`. This verifies include syntax and SPIR-V validity for the helper fixture, but not integration into the real Scene Render, descriptor binding, Vulkan LUT upload, GPU screenshot comparison or timing.


## 12. GLSL source and ordered transfer primitives

The shared GLSL include now mirrors the CPU directional-source correction with `gargApplyDirectionalDiskSource()`. The caller supplies the two legacy tint values, `diskTint(r,0)` and `diskTint(r,toward)`; the helper applies the same cubic beaming factor, validates the dot-product domain and tint denominator, and preserves exact source values for `toward=0`. It returns a validity flag so a future Scene Render caller can reject an unsafe sample rather than divide by a near-zero channel.

The include also now provides `gargAccumulateDiskSegment()`, which implements the ordered Beer–Lambert recurrence:

[
L_{i+1}=L_i+T_i S_i(1-e^{-Delta	au_i}),
qquad
T_{i+1}=T_i e^{-Delta	au_i}.
]

The function takes `transmittance` as an `inout` parameter. The Scene Render caller must keep that same variable alive across quadrature nodes, both annulus intervals, and both legs of a broken ray. It must not reset `T` between intervals or at the lens turn point.

These helpers are called by `scene/shaders/singularity/scene_analytic.frag`; that shader and its LUT descriptors are exercised by the diagnostic Scene Render path. The timestamp harness loads generated benchmark binary LUT files; the older convenience smoke still uses synthetic data. The fixture `tools/tests/shaders/analytic_disk_include_test.frag` includes the shared file, calls the relevant functions and is compiled for Vulkan 1.2 in GitHub Actions; the resulting SPIR-V passes `spirv-val`. The workflow at this earlier checkpoint ran the 46-test CPU suite and a GLSL/SPIR-V include fixture; those checks established only compile-time contracts. Since then the native UBO/descriptor contract and diagnostic Scene/Post pipeline have been implemented and exercised on the target GPU. The current remaining gaps are GPU/CPU numerical equivalence, visual acceptance and main-application integration.


## 13. CLI generation smoke test

The CI suite now invokes the actual `generate_disk_material_lut.py` command line with a small test profile. The test verifies that the output parent directory is created, the file is written, the 88-byte `GARG1DMT` header reports the requested version and sample counts, the payload has the expected size, and every decoded float32 value is finite. This closes the gap between testing `encode_profile()` in isolation and testing the generator's actual file-writing path.

GitHub Actions run [#34](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46460343283) passed all 46 Python tests and the Vulkan 1.2 GLSL/SPIR-V include fixture. The strict readers reject malformed version-1 deflection and material files before any upload. The profile CLI test intentionally uses a reduced sample count. The native C++ loader, upload and GPU sampling are now exercised by the diagnostic benchmark with generated benchmark-profile files; the full production-default asset generation/package path and main-application startup integration remain unverified.


## 14. Versioned LUT binary readers and native upload contract

The two binary files now have strict reference readers in `tools/lut_binary.py`, tested by `tools/tests/test_lut_binary.py`. The deflection format is `GARG1DLT` v1 with a 72-byte `<8sII7d>` header and one float32 angle sample per texel. The disk material format is `GARG1DMT` v1 with an 88-byte `<8sIIII8d>` header and RGBA float32 samples storing `{K,S0.r,S0.g,S0.b}`.

The readers validate exact file length (including rejection of trailing bytes), magic/version, dimension minima, finite metadata, physical parameter domains and finite nonnegative payload channels. Tests mutate the files deliberately to cover invalid magic/version/counts, invalid domains, NaN/Inf, negative channels, truncated data and trailing bytes. The material CLI smoke test now decodes its own actual output through the strict reader.

The full byte-offset table, index-to-impact/radius reconstruction, Vulkan format candidates and upload/lifetime constraints are documented in `docs/LUT_BINARY_FORMATS.md`. The follow-on feature branch now adds C++20 CPU decoders and a standalone VulkanLutTextures owner. The owner checks sampled/transfer-destination support for `VK_FORMAT_R32_SFLOAT` and `VK_FORMAT_R32G32B32A32_SFLOAT` 1D images, uploads validated float32 arrays via staging, and transitions them to shader-read layout. CI compile/link passed; the RX 5600 XT timestamp benchmark subsequently loaded and sampled generated binary LUT files in the diagnostic Scene Render path under Synchronization Validation.

 
## 16. Generator parameter validation — 2026-11-30

The offline material-profile generator now validates that every scalar material parameter is finite before doing the expensive azimuth/phase sampling or writing output: seed, color mix, inner/outer radius, scale-height base/slope, alpha scale and maximum alpha. This closes a real CLI edge case where `--color-mix nan` could otherwise propagate NaN into the generated float32 payload.

Regression coverage:
- NaN and infinity for seed/color mix;
- infinite outer radius, height base and alpha scale;
- NaN scale-height slope and maximum alpha;
- an actual CLI invocation with `--color-mix nan`, which must fail and must not create the output file.

GitHub Actions run [#55](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46471927967) passed all 48 Python tests in 11.046 s, compiled the Vulkan 1.2 helper-include fixture, and passed `spirv-val`. The tested source/test commit is `f71f1f4931950595f770947cd213caa4fa60b1ca4`; the following `9f4d1f30bd310d96d51be985f7156a795b619f08` commit only removed whitespace from the test file. This still does not represent a native C++ build or GPU execution.


## 17. Native-source integration checkpoint — 2026-12-01

The published integration branch contains the imported C++20/xmake application and the native Vulkan/Xlib smoke scaffolding. Earlier statements that the integration source was not published are historical and superseded.

The current feature branch work/native-lut-binary-loader selectively ports the analytic prototype improvements rather than merging the divergent PR #2 history. Its additions include the material LUT generator, strict Python binary readers, expanded quadrature/transfer tests, a fuller GLSL include fixture, native C++20 CPU decoders, and a standalone Vulkan 1D image uploader.

The Gaussian-coordinate CPU results remain finite-corpus estimates, not global worst-case error or GPU cost bounds. Target-device upload validation has passed for both synthetic 1D LUT images on the RX 5600 XT (10 seconds, 604 frames, 0 validation errors/warnings). Descriptor-backed diagnostic shader sampling and Scene/Post GPU timings have since been completed. Background lens remapping, GPU/CPU numerical equivalence, screenshot A/B, production asset/startup integration and complete main-application build/run remain unverified. Preserve the old disk volume raymarch only as a visual reference; do not restore it for disk thickness.


## Latest visual comparison checkpoint — 2026-12-01

The user's supplied analytic/legacy screenshots exposed a central foreground-disk cutout. Source comparison traced it to an early analytic captured-ray return before disk integration; the old Scene retained previously accumulated disk radiance on capture. The analytic path now integrates the incoming near-side segment and preserves it while suppressing background/outgoing/ring contributions for captured rays.

The same comparison found that the analytic photon-ring Gaussian used `impact - 1.28*bCritical`, while the legacy profiles use minimum physical radius centered at 1.45 and 1.28. A closed-form Schwarzschild turning-radius inversion now maps impact to the proper radial coordinate before evaluating both profiles. Python tests cover the critical-radius and 1.45 round-trip cases.

The code-bearing commit `37b56cb0a5f62eed725e7365a5a2a2c0619a2d5b` passed Actions run [#46720572781](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46720572781), including production Scene shader SPIR-V validation and the native two-pass probe build. The supplied screenshot remains the pre-fix visual result; a fresh real-LUT capture on RX 5600 XT is required before judging whether the correction matches the reference. The total-deflection LUT/broken-ray trajectory remains approximate, and complete legacy Post/shadow-mask port is outstanding.


## Lower front/back ring merge — 2026-12-01

The uploaded crop shows the back/top arc separated more clearly than the lower structures. Source inspection identifies three independent candidates: (1) the new finite Gaussian scale height, unlike the legacy thin `y=0` surface sample; (2) a single-turn broken-ray geometry that cannot reproduce exact high-curvature disk crossings; (3) overlapping post-composited radial glow terms.

The default H profile gives FWHM `≈1.407H`, or 0.284–0.673 scene units from inner to outer disk. The legacy `uThick>0.01` volume branch is disabled at `uThick=0.01`; the base disk is instead sampled at a plane crossing. Matching the vertical integrated alpha in GARG1DMT does not guarantee matching the edge-on projected image.

Next validation: deterministic GPU A/B with current/thin H (generator and Scene integrator parameters kept in sync), then ring terms off/on at fixed H, then inspect lower-pixel incoming/outgoing intervals versus the legacy curved orbit. No source fix is accepted until the new GPU images are compared; don't restore the old raymarch.
