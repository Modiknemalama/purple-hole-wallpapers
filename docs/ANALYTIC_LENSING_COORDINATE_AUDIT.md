# Analytic lensing coordinate audit

Status: source-level mathematical correction for the standalone LUT prototype. The current GitHub Actions suite passes 46 Python tests, including strict version-1 readers for both binary LUT formats and a CLI writer/reader smoke test. The same run compiles the shared analytic GLSL include through a Vulkan 1.2 fragment fixture; `spirv-val` accepts the result. Verified in run [#34](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46460343283) (17.917 s for the CPU suite, followed by GLSL/SPIR-V validation). This is not a GPU execution or native Scene Render test; no Vulkan descriptor/upload integration or screenshot A/B has been performed.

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

 
## Remote verification checkpoint — 2026-11-30

The current GitHub branch inventory was checked recursively: all six published branches lack native C/C++ files and build-system entry points. The `integration/upstream-azpepoze-dbc43d6` branch is not present remotely, so this audit's 1D deflection LUT and broken-ray analysis still have no native renderer callsite. The previously documented local import commit is not evidence that the source is available on GitHub.

The latest observed PR #2 Actions run is [#41](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46461825407): 46 Python tests passed in 16.800 s, the Vulkan 1.2 helper include compiled, and SPIR-V validation passed. This does not validate the actual broken-ray trajectory, camera-radius tolerance, Scene Render, or GPU output. The thin-lens/broken-ray approximation and fixed `uLens=0.9`, `R_o=24` assumptions remain unvalidated visually.
