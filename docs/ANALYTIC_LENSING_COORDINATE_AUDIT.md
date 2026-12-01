# Analytic lensing coordinate audit

Status: this document records the source-level coordinate and mass-normalization audit for the analytic lensing prototype. Its original 46-test Python/GLSL fixture result is historical. The later PR #5 branch adds native LUT readers/upload, descriptors and a diagnostic analytic Scene→HDR→Post shader path; the RX 5600 XT has executed that path with synthetic LUTs. This does not yet validate the production LUT profile, target-GPU background orientation, CPU/GPU numerical equivalence or final screenshot A/B. The background source now selects the bent outgoing direction and uses the active legacy starfield, but the updated shader has not yet been verified on the target GPU.

## Scene values found in the legacy source

- `scene/materials/singularity/raymarch.json`: `uLens = 0.9`.
- `scene/scene.json`: `cameraDistance = 24.0 + 0.25*sin(...)`, so the observer radius is approximately 24 scene units, not 24 Schwarzschild masses.
- `scene/shaders/singularity/raymarch.frag`: `h2 = dot(cross(p,v),cross(p,v))*uLens`; the acceleration is `-1.5*h2*p/(r^5)`; the ray is marked captured at `r < 1`.
- SceneScript's shadow-radius calculation uses `impact = 2.598*L` and `sqrt(1-L/cameraDistance)`, where `L=0.9`.

## Effective mass normalization

In the weak-field limit, the legacy acceleration gives a leading deflection magnitude of approximately `2*uLens/b`. Schwarzschild's leading deflection is `4*M/b`; matching the two gives

\[
M_{\mathrm{eff}} = \frac{uLens}{2} = 0.45.
\]

This also matches the legacy shadow parameter because `3*sqrt(3)*M_eff = 2.598*uLens`. It is a compatibility normalization for the existing fixed `uLens`; it does not prove that the legacy numerical integrator is an exact Schwarzschild solver.

Use `R_o = 24` scene units. The corresponding values are:

| Quantity | Value |
|---|---:|
| Effective mass | 0.45 |
| Critical impact `3√3 M_eff` | 2.338268590 |
| Hybrid split `15 M_eff` | 6.75 |
| Observer tangent impact | 24.463065189 |
| Default table maximum with 1e-4 margin | 24.460618882 |

The old `r < 1` capture cutoff is a separate legacy scene rule. Do not silently reinterpret that artistic cutoff as the effective metric horizon `2*M_eff = 0.9`; preserve/compare capture behavior explicitly during visual integration.

## Finite-observer flat-space reference

The LUT parameter `b` is the Schwarzschild impact parameter. For a static observer, the local launch angle obeys

\[
\sin\alpha = \frac{b}{R_o}\sqrt{1-\frac{2M_{\mathrm{eff}}}{R_o}}.
\]

A flat-space ray with the same local launch angle has Euclidean impact `R_o*sin(alpha)`. Therefore its angular sweep is

\[
\Phi_{\mathrm{flat}} = \frac{\pi}{2} + \arccos(\sin\alpha).
\]

The previous expression `π/2 + acos(b/R_o)` incorrectly treated the curved-spacetime impact parameter as the Euclidean impact parameter. This overestimated the deflection toward the high-impact edge of the LUT.

## Corrected numerical spot-check

Using `M_eff=0.45`, `R_o=24`, `b_split=6.75`, `b_max=24.460618882`, 2048 entries and 1000 interpolation probes:

- Corrected deflection endpoints: approximately `8.808638 .. 0.039490` radians.
- Maximum interpolation error in the independent spot-check: approximately `0.000138` radians.
- At impact `b≈23.3827`, the old flat-reference formula gave approximately `0.1240` radians; the corrected same-local-angle reference gives approximately `0.0530` radians.

These spot-checks supplement (but do not replace) the checked-in regression tests. The local-angle flat reference, tangent-domain maximum, quadrature convergence and LUT interpolation tests pass in GitHub Actions. The complete CPU suite now has 46 passing tests, including strict validation of both binary LUT formats and the disk-material CLI writer/reader path; the same workflow also compiles a wrapper that includes `analytic_disk.glsl` for Vulkan 1.2 and validates the resulting SPIR-V. The table remains a fixed-radius / fixed-uLens approximation and still needs visual comparison before the native Vulkan renderer can rely on it.

## Remaining compatibility checks

1. Keep `uLens=0.9` fixed for this table, or regenerate/reparameterize the table if lens strength becomes variable.
2. The camera radius oscillates by ±0.25 scene units; `R_o=24` is a fixed-radius approximation that needs screenshot A/B verification.
3. The current broken-ray helper still places its bend at the Euclidean closest point of the incoming straight ray. This is not the Schwarzschild turning radius; the 1D total-deflection LUT does not encode the full trajectory.
4. Confirm the capture/shadow boundary, far-side disk crossings and photon-ring appearance before treating this approximation as accepted.

 


## Integration status — 2026-12-01 — updated after target-GPU benchmark

The analytic coordinate/LUT model is now present on `work/native-lut-binary-loader` in the native C++ reader and diagnostic Vulkan Scene shader. The timestamp benchmark generates GARG1DLT/GARG1DMT files, loads them through the native readers and executes the LUT-backed Scene→HDR→Post path on the RX 5600 XT under Synchronization Validation.

The coordinate model remains a compatibility approximation:
- `uLens=0.9`, (M_{eff}=0.45), and observer radius around 24 are fixed benchmark/runtime assumptions for the current analytic path.
- The table stores total deflection angle, not a complete geodesic trajectory; `gargBuildBrokenRay()` places its turn at the Euclidean closest point.
- SceneScript camera radius varies around 24 by approximately ±0.25, while the diagnostic benchmark freezes the camera pose. Revisit table/runtime parameter agreement when typed SceneState and animation are integrated.
- `scene_analytic.frag` now routes the background lookup through `gargSelectBackgroundDirection()`: lensed rays (`rayStatus == 1`) use the bent `outgoingDirection`; direct rays retain `rayDirection`. Captured rays return before background evaluation. A regression test checks the positive rotation sign against a simple observer/ray geometry and checks that the production callsite uses the selector. The new CI workflow also compiles the production analytic Scene fragment shader itself. These checks still need to run on the updated PR head and on the target GPU.
- `scene_analytic.frag` now samples the active legacy multi-scale starfield through the selected background direction: lensed rays use `outgoingDirection`, direct rays use `rayDirection`. The port preserves the original 7.3 seed, four grid scales, cluster boosts, star tint/twinkle and bright-star spikes. Nebula and atmosphere are omitted because the checked-in material disables them (`uNebula=0`, `uAtmo=0`). Star orientation, displacement, far-side crossings, capture/shadow boundary and photon-ring appearance still need deterministic target-GPU visual review.
- GPU/CPU numerical equivalence for the actual fragment shader is not established by CPU reference tests or timestamp benchmarks.

Current state: analytic LUT math and diagnostic shader callsite implemented; background direction selection and the active legacy starfield are wired into the shader. Generated benchmark-file loading and prior target-GPU execution were demonstrated before the starfield port. Updated-head CI/GPU validation, post-port performance measurement, background visual A/B, production application lifecycle and exact geodesic accuracy remain open.
