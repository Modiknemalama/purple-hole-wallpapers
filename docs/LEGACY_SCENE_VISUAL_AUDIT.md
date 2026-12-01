# Legacy scene visual audit and analytic replacement

Status: initial source audit at `fe5a0370760cce836e2a1369624441496dafd1e9`, with background direction and active starfield source updates through `4cac572a7bd3a3a07c7bf12c2e2b12aed84ff533` on `work/native-lut-binary-loader` (2026-12-01). This remains a source-level review, not a screenshot A/B or a claim of visual parity.

## Executive conclusion

Keep `scene/shaders/singularity/raymarch.frag` and the old Post shader as visual references only. Do **not** copy their gravitational integration loop or restore volumetric raymarching for disk thickness.

The legacy Scene shader is not a stochastic path tracer. It traces one deterministic camera ray per fragment, numerically bends it with a variable-step force/integration loop, and uses the same loop to accumulate media. The replacement is a different rendering model:

1. Generate a 1D impact-parameter → total-deflection LUT offline.
2. At runtime, compute the impact parameter for the camera ray, reject captured rays, and construct a two-segment broken-ray approximation.
3. Intersect each straight segment with the disk's annular footprint analytically.
4. Integrate the disk's Gaussian vertical density with a bounded quadrature in a Gaussian coordinate (using an exact erf column integral for the near-vertical limit).
5. Accumulate radiance and transmittance in front-to-back Beer–Lambert order using a second 1D radial material LUT.
6. Render into per-frame HDR `RGBA16F`, then run the separate Post pass.

This removes the expensive per-pixel numerical gravitational stepping and the old disk-volume raymarch. The remaining quadrature is bounded integration over analytically found intervals, not a uniform raymarch along the whole camera ray.

## 1. What the legacy scene actually does

Primary source files:

- [Legacy Scene fragment shader](../scene/shaders/singularity/raymarch.frag)
- [Legacy Post fragment shader](../scene/shaders/singularity/post.frag)
- [SceneScript and scene parameters](../scene/scene.json)
- [Legacy Scene material](../scene/materials/singularity/raymarch.json)
- [Legacy Post material](../scene/materials/singularity/post.json)
- [Two-pass effect definition](../scene/effects/singularity/effect.json)

### Gravitational ray integration

The old fragment shader starts with camera position `p` and ray direction `v`, derives `h² = |p × v|² * uLens`, then repeatedly updates velocity and position with an acceleration proportional to `-1.5 * h² * p / r⁵`. The step length depends on radius, is clamped, and may be reduced near the disk. The loop is capped at 160 iterations; the current material sets `uSteps = 80`. It terminates on the legacy capture rule `r < 1` or after the ray has escaped.

That is a deterministic numerical ray/ODE integration, not Monte Carlo path tracing: there are no stochastic bounce paths, BRDF samples or multi-bounce light transport. The cost comes from doing many sequential position/velocity updates per pixel, with additional procedural-media work inside the loop.

The legacy path bends the background too: after the integration it uses the final direction `normalize(v)` for the starfield and nebula lookup. The analytic shader now selects `outgoingDirection` for a lensed ray and preserves `rayDirection` for a direct ray. It also ports the active legacy multi-scale starfield: the four hash-grid levels, cluster boosts, star tint, twinkle and bright-star spikes, with the original seed 7.3 and 0.82 background scale. The legacy nebula and atmosphere are omitted because the checked-in material sets `uNebula=0` and `uAtmo=0`. Target-GPU orientation and visual A/B remain outstanding.

### Disk, thickness and overlays

The legacy disk is an annulus with inner radius 2.9 and outer radius 10.8. The base sheet material uses radial heat/tint, rotating four-octave procedural noise, radial grooves, a density envelope, and a direction-dependent beaming/tint correction.

Important default values in the checked-in material:

| Parameter | Value | Effect in this scene |
|---|---:|---|
| `uDiskOut` | 10.8 | Outer disk radius |
| `uLens` | 0.9 | Legacy lens strength |
| `uSteps` | 80 | Numerical ray integration iterations |
| `uThick` | 0.01 | The old volumetric disk branch is effectively disabled |
| `uDust` | 0.03 | Low-level diffuse dust is enabled |
| `uMeteors` | 48 | Up to 48 procedural orbiting meteor points/trails |
| `uArcs` | 2.0 | Inner-disk arc/ridge glow enabled |
| `uEmbers` | 0.06 | Sparse embers enabled |
| `uGlitch` | 0.99 | Glitch envelope can activate |
| `uNebula` | 0 | Nebula contribution is disabled by the scene preset |
| `uJets`, `uHolo`, `uFg`, `uAtmo` | 0 | Jets, holographic rings, foreground volume and atmosphere are disabled |

The thickness detail matters: the old volume branch is guarded by `uThick > 0.01`, while the material sets it to exactly `0.01`. Therefore the reference scene is not currently using that volumetric disk march. It mostly renders the disk at a detected plane crossing with `diskSample()`. Do not infer that the old thick-volume branch is a required visual feature.

The active base-sheet details to preserve selectively are:

- Radial hot/mid/outer color gradient and the disk heat envelope.
- Rotating turbulent swirl and subtle radial grooves.
- Directional brightness/tint change (the legacy `beamF` and `diskTint` correction).
- Cyan high-intensity swirl highlights and inner arc ridges, including the cyan↔magenta accent.
- The active orbiting meteors and their short trails.
- Sparse dust and embers, if they remain visually important after the analytic core is integrated.
- The disk edge profile and the dark central capture/shadow region.

The shader also contains sector glitches/chromatic accents, holographic ring planes, jets and foreground effects. Most of those are disabled by the current scene material. The material LUT intentionally does not bake these high-frequency or independently animated overlays into the smooth radial volume profile.

### Background, silhouette and composition

The old starfield is always active and uses clustered, multi-scale procedural stars with per-star tint, twinkle and occasional spikes. The nebula function is present, but its final contribution is multiplied by `uNebula=0` in the checked-in scene preset. The old shader adds two soft ring terms based on the closest radius reached by the integrated ray; these are artistic glow/ring accents, not a full photon-ring solution.

SceneScript animates camera azimuth/elevation, a small camera-radius oscillation around 24 units, pointer parallax, phase, glitch envelope and a 1.6-second click pulse. It also retains a fixed composition offset and a -14° roll. These values are independent of the raymarch implementation and should be preserved in SceneState/animation unless a deliberate visual redesign is requested.

### Legacy Post pass

The effect definition is explicitly two passes: Scene into `_rt_SingularityBH`, then Post samples that image. Keep this separation in the Vulkan version.

The old Post shader includes glitch slice/block displacement, radial ripple/click-pulse coordinates, chromatic aberration, radial shadow masking, glow, anamorphic streaks, scanline modulation, tear-line glitch, vignette, tone/gamma/color adjustment and grain.

With the checked-in Post material, the three chromatic samples, eight glow taps and sixteen anamorphic taps are enabled: 27 texture sampling operations per fragment in the shader. The ten radial-ray taps and ripple are disabled. This is a count of shader sampling operations, not a guarantee of 27 separate physical memory transactions. The current native benchmark's `minimal` and synthetic `spatial27` Post modes are diagnostic workloads, not a completed port of this legacy Post shader.

## 2. The optimized analytic Scene model

### A. Offline deflection LUT

`tools/generate_deflection_lut.py` solves the turning-radius relation for each impact parameter, evaluates the finite-observer Schwarzschild angular integral offline, and stores the total bend in `GARG1DLT`.

Defaults are 2048 float32 samples, effective mass 0.45 (the compatibility normalization for legacy `uLens=0.9`), observer radius 24, and 1024 Simpson integration steps per radial integral. The sample coordinate is hybrid: logarithmic near the critical impact parameter, where deflection changes rapidly, then linear toward the observer's tangent domain. This allocates resolution where a uniform table would undersample the near-capture region.

At runtime, `gargImpactParameter()` obtains the impact parameter from the observer/ray geometry and the static-observer lapse. Rays at or below the critical impact are captured. Other rays sample the 1D LUT and rotate the outgoing direction around the orbital-plane normal.

**Known approximation:** the LUT stores total deflection angle, not the complete `r(φ)` geodesic. `gargBuildBrokenRay()` keeps the incoming straight segment until the Euclidean closest point and then turns the outgoing segment. It is intentionally a bounded thin-lens/broken-ray model, not an exact Schwarzschild trajectory. Far-side crossings, capture boundary and photon-ring appearance still need coordinate tests and visual A/B.

### B. Offline disk material LUT

`tools/generate_disk_material_lut.py` takes the smooth/base part of the old disk material and averages it over azimuth and phase. The default profile has 128 radial entries and uses 128 angular samples × 64 phase samples per radius.

Each radial texel stores:

- `R = K(r)`: effective Gaussian extinction coefficient.
- `GBA = S₀(r).rgb`: mean source function/radiance.

The generator converts the averaged legacy surface alpha into an equivalent Gaussian-volume optical depth and normalizes the source radiance by the mean alpha. At runtime this gives a compact radial profile without re-running the old procedural density field for every volume sample.

This is an averaged smooth-core representation: it preserves the broad radial color/heat/density character, not the exact instantaneous azimuthal turbulence pattern. Directional beaming/tint is restored at runtime by applying the legacy source correction to `S₀`; it changes source radiance, not extinction.

The LUT deliberately excludes cyan filaments, sharp arcs, holograms, glitches and meteors. Those should remain separate, selectively enabled surface/detail overlays so they can animate and be tuned without corrupting the core extinction profile.

### C. Analytic annulus intersections

For each straight ray leg, the shader projects the path into the disk XZ plane and intersects it with the outer cylinder. It subtracts the inner-cylinder interval, yielding zero, one or two annulus intervals. There is no need to march through empty space looking for a disk crossing.

Each interval is split at known radial-envelope boundaries and the planar closest-approach point. Radial changes are handled with a small capped number of subdivisions. This isolates the places where the radial material profile changes and avoids a large uniform sequence of arbitrary steps.

### D. Bounded Gaussian-coordinate integration

The disk's vertical density is represented by a Gaussian profile:

`ρ(r,y) ∝ K(r) · exp(-1.4 y² / H(r)²)`, with `H(r)=0.10+0.035r` in the current diagnostic call site.

The integrator uses three-point Gauss–Legendre nodes. Shallow pieces are integrated in path distance; steep pieces are transformed to a Gaussian coordinate `x=√1.4·y/H_ref`, with bounded cuts across the Gaussian support. Near-vertical paths use the analytic error-function column integral, avoiding an unstable division by a very small vertical direction component.

This is numerical quadrature, but it is not the old raymarch: its domains are analytically bounded first, the number of radial subdivisions and Gaussian nodes is capped, and it does not advance a gravitationally accelerated ray through the entire scene.

### E. Ordered optical compositing

For every quadrature node, the shader computes `Δτ = K(r) · GaussianWeight`, then applies Beer–Lambert transfer front-to-back:

- `segmentT = exp(-Δτ)`
- `segmentAlpha = 1 - segmentT`
- `L += T · S₀ · segmentAlpha`
- `T *= segmentT`

The same transmittance is carried through all annulus intervals and both legs of the broken ray. It is never reset at the bend. This avoids step-size-dependent alpha and correctly orders near-side/far-side disk contributions within the chosen broken-ray approximation.

## 3. What is implemented versus what is still missing

| Area | Current analytic branch | Required follow-up |
|---|---|---|
| Lensing | GARG1DLT generation/reader/upload, impact parameter and broken-ray call site | Direction/sign regressions, far-side/capture validation, assess approximation against image references |
| Smooth disk core | GARG1DMT profile, radial material sampling, annulus intervals, bounded Gaussian quadrature, Beer–Lambert transfer | GPU-vs-CPU adversarial-ray error budget and target-GPU visual A/B |
| Background | Active legacy multi-scale starfield ported; bent-direction selection for lensed rays and incoming-direction fallback for direct rays | Verify orientation/parallax and star displacement on the target GPU; nebula remains omitted because it is disabled in the default preset |
| Ring/shadow | Analytic impact-space ring accent and critical capture cutoff | Match apparent shadow diameter/edge and ring width to the legacy composition |
| Turbulence/filaments | Radially averaged core only | Restore selected animated swirl highlights as sparse surface overlays, not volume raymarch samples |
| Arcs/meteors/embers/dust | Not fully represented in diagnostic analytic Scene | Reintroduce only active/desired layers with bounded analytic or screen-space evaluation |
| Disabled legacy effects | Most are zero in the current material | Do not port jets/holograms/foreground/nebula merely because functions exist |
| Post | Separate native diagnostic Post path and synthetic benchmark modes | Port/tune the enabled legacy post effects in the separate Post pass; compare texture-tap budget and visual quality |
| Animation | Diagnostic shader accepts a phase and fixed UBO fields | Move SceneScript camera/parallax/pulse/glitch parameters into typed SceneState and preserve their behavior |
| Application | Diagnostic Scene→HDR→Post presenter is runnable | Main app still uses upstream Sokol/Slang; integrate native owners and production assets before deleting old backend |

## 4. Recommended port order

1. The active legacy starfield and background-direction selection are now wired into the analytic shader. Verify star positions, bend direction and screen orientation on the target GPU with fixed camera/phase captures before accepting the coordinate mapping.
2. Establish deterministic SceneState and a fixed camera/phase profile. Verify the capture boundary, far-side disk intervals and broad shadow/ring composition.
3. Complete the smooth analytic core A/B against the legacy shader. Do not require per-frame equality for details that are intentionally averaged into the LUT.
4. Add selected details as independent overlays: arcs, cyan filaments/highlights, meteors, sparse embers and subtle dust. Preserve the current material's enabled/disabled states rather than porting every dormant branch.
5. Port the legacy Post look into the separate Post pass, starting with the currently enabled shadow, chromatic aberration, glow, anamorphic streaks, glitch, scanline/tear, vignette, tone/color and grain effects.
6. Preserve SceneScript camera motion, pointer smoothing, composition, glitch timing and click pulse through typed SceneState.
7. Perform deterministic GPU captures and per-pass profiling on the RX 5600 XT. Choose render scale only after visual review.

## 5. Acceptance constraints

- Do not restore the old per-pixel gravitational integration loop.
- Do not restore the old disk-volume march to implement thickness.
- Do not replace the analytic disk with a full-scene path tracer or raymarcher.
- Keep the analytic two-segment lens model explicit about its limitations; do not describe it as an exact GR solver.
- Keep the Scene Render target linear HDR `RGBA16F` and Post as a separate pass.
- Keep the legacy shaders as A/B references until visual acceptance; they are not the target runtime implementation.

## Source and verification notes

The initial audit itself was source inspection only. Subsequent source patches added `gargSelectBackgroundDirection()`, routed the background through the selected bent direction, and ported the active legacy starfield while omitting the disabled nebula/atmosphere contributions. A Python regression module and a CI compile step for the production Scene shader were also added. No build, test, capture or new benchmark has yet been confirmed for the updated head.

Performance evidence already recorded in [Vulkan benchmark results](VULKAN_BENCHMARKS.md) is diagnostic-only: it measures the analytic probe and Post workloads, not a legacy-vs-analytic visual or performance A/B. The main executable is still on the upstream Sokol App/GFX + runtime Slang path, and the diagnostic native Vulkan presenter is not yet attached to the main application lifecycle.


## Captured-ray foreground disk compositing — 2026-12-01

The new/legacy screenshot comparison exposed a hard cut through the bright disk at the shadow boundary. Source inspection identified the cause:

- In the legacy `raymarch.frag`, `col` is accumulated while the ray advances. When `r < 1.0`, the shader marks the ray captured and exits the loop, but it does not clear the radiance already accumulated. The final `if (!captured)` block suppresses only the background and the two artistic ring terms.
- The analytic Scene shader previously returned a near-black color immediately when `impact <= bCritical`. That happened before `gargBuildBrokenRay()` could return status 2 and before the analytic disk integrator ran. Consequently, foreground/near-side disk radiance was discarded for every captured pixel.
- The legacy Post shader additionally uses a luminance-aware radial shadow mask (`keep` / `shadowMul`) so bright scene pixels are not blindly erased by the shadow mask. The current diagnostic `post_probe.frag` only tone-maps; the full legacy Post look remains a separate porting task. It cannot restore scene radiance that the Scene pass has already discarded.

The analytic path now lets `gargBuildBrokenRay()` classify captured rays, integrates the incoming straight segment up to its Euclidean closest approach with the same disk LUT/quadrature/Beer–Lambert path, then returns without sampling the background, constructing an outgoing leg, or adding the photon-ring accent. This mirrors the legacy compositing contract while keeping the dark capture region and avoiding the old gravitational or disk-volume raymarch.

This is deliberately bounded: the total-deflection LUT does not provide the captured geodesic trajectory, so this first correction preserves only the incoming near-side segment. It does not claim to reproduce repeated near-photon-sphere disk crossings or far-side lensed images. The target-GPU screenshot must confirm whether this is sufficient for the reference's central disk strip.


## Ring profile coordinate mismatch — 2026-12-01

A second source-level discrepancy affects the ring at the shadow edge. The legacy shader defines its two soft ring accents in the ray's minimum coordinate radius:

- `exp(-((minR - 1.45) * 3.4)^2) * 1.2 * (0.55 + 0.45*T)`
- `exp(-((minR - 1.28) * 6.0)^2) * 0.45 * (0.5 + 0.5*T)`

The analytic shader had instead centered one narrow Gaussian at `1.28 * bCritical`. This mixes two different coordinates: `minR` is a physical turning radius, while `bCritical` is an impact parameter. For the matched lens profile `M=0.45`, the outer turning point obeys `b^2 = r^3/(r - 2M)`; the legacy first center `r=1.45` maps to `b≈2.35435≈1.00688 bCritical`, not `1.28 bCritical≈2.993`. At the critical edge the old radial profiles remain strong (approximately 0.89 and 0.84 before their amplitude factors), while the previous analytic Gaussian contributed only about 0.00045. This accounts for a pronounced dark gap between the shadow and the analytic ring.

The analytic shader now inverts the outer Schwarzschild turning-radius relation with the closed-form cubic root

`r_turn = (2b/√3) cos((1/3) acos(-bCritical/b))`,

then applies the legacy two Gaussian radius profiles and amplitudes only to escaping/lensed rays, matching the legacy `if (!captured)` gate. The mapping is mathematically exact for the selected Schwarzschild impact parameter; the old renderer's numerical orbit and artistic ring remain an approximate visual reference, so target-GPU A/B is still required.


## 2026-12-01 — Latest source correction and CI result

The captured-ray foreground-disk and turning-radius ring corrections are in code HEAD `37b56cb0a5f62eed725e7365a5a2a2c0619a2d5b`. GitHub Actions run [#46720572781](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46720572781) passed, including production Scene shader compilation/SPIR-V validation and the Scene→HDR→Post probe build. This confirms source/build contracts only. A new RX 5600 XT real-LUT screenshot is still required to accept the visual correction.

The first correction preserves only the captured ray's incoming disk leg up to its Euclidean closest point; it is not an exact captured geodesic. The second applies both legacy ring Gaussian profiles in the Schwarzschild outer turning-radius coordinate. The diagnostic Post still omits the legacy luminance-aware shadow mask and other enabled post effects.


## Cropped black-hole capture — lower near/far ring merge — 2026-12-01

Reference capture supplied by the user: [`test-screen/уже обрезан.jpeg`](https://github.com/Modiknemalama/Gargantua-Delta9/blob/main/test-screen/%D1%83%D0%B6%D0%B5%20%D0%BE%D0%B1%D1%80%D0%B5%D0%B7%D0%B0%D0%BD.jpeg), added in `Modiknemalama/Gargantua-Delta9` commit `72f576e5a2373d929b09929c0c78e666d22da48c`. The image is a separate-repository asset; its commit does not identify which `purple-hole-wallpapers` shader HEAD produced it.

### Visual observation

The top/back arc remains relatively narrow and separated. On the lower side, the two luminous structures lose their dark gap and blend into a broad cyan-violet bridge. The diagonal disk band also remains bright across the center. This is a geometric/compositing separation issue, not just an overall exposure difference.

### Source comparison: facts

1. **Legacy disk is a plane-crossing surface, not the current Gaussian volume.** In `raymarch.frag`, `diskSample(hp,...)` is called when `p.y*prev.y < 0` and evaluates one intersection at `hp.y=0`. The separate volume branch is guarded by `uThick > 0.01`, while the checked-in material sets `uThick=0.01`; it is therefore disabled. The reference does not use a finite Gaussian disk thickness through that branch.
2. **The analytic core has a finite Gaussian scale height.** The current Scene call sites and material LUT profile use `H(r)=0.10+0.035r`: H=0.2015 at r=2.9 and H=0.478 at r=10.8. For `exp(-1.4*y²/H²)`, the full width at half maximum is `2*sqrt(ln(2)/1.4)*H ≈ 1.407H`, i.e. about 0.284–0.673 scene units across the annulus. The LUT generator converts legacy mean surface alpha into an equivalent Gaussian volume extinction, preserving the normal-incidence integrated optical depth, but that does not make its projected edge-on shape identical to the zero-thickness plane sample.
3. **The analytic path is only a two-segment broken ray.** `gargBuildBrokenRay()` keeps the incoming Euclidean straight segment to its closest point and rotates one outgoing straight segment by the total LUT deflection. Each leg can intersect the annulus in up to two intervals, and the code correctly carries one front-to-back transmittance through the ordered intervals/legs. However, the two straight segments do not reproduce the continuous high-curvature orbit or its exact disk-plane crossing locations near the photon sphere. Correct interval ordering cannot compensate for an incorrect path geometry.
4. **The legacy `minR` ring profiles are artistic terms on a different path model.** The old shader derives `minR` from its own numerical acceleration loop. Mapping the impact parameter to an exact Schwarzschild turning radius is mathematically exact for that Schwarzschild model, but it is not guaranteed to reproduce the legacy loop's `minR`; the earlier weak-field mass match does not establish full trajectory equivalence. The two radial Gaussians also overlap by construction and are added after Scene radiance, so they can reinforce a bridge rather than encode separate front/back surfaces.

### Likely explanation and confidence

The finite Gaussian scale height is the strongest directly measurable difference from the reference and is a plausible contributor to the lower merge. The single-turn broken-ray geometry is a second, independent likely cause of incorrect placement/overlap of the front and back disk images. The radial ring glow can amplify the merge. The screenshot alone cannot identify the relative contribution of these three effects, and it is not currently tied to a confirmed renderer commit.

### Controlled next experiments (do not change all three together)

1. Hold camera, phase, LUT impact profile, Scene scale and Post fixed. Render a baseline with current H, then a thin-profile variant with both generator metadata and Scene call-site H reduced by the same factor. Compare lower-arc gap width and total disk optical depth. Do not change only the LUT generator: the integrator's H must match the profile's H.
2. With the chosen H fixed, render the same frame with both artistic ring Gaussian additions disabled, then enabled. This isolates halo overlap from disk-volume overlap.
3. If the merge remains with a thin profile and ring accents disabled, inspect actual incoming/outgoing annulus intersection coordinates for the lower pixels against the legacy continuous orbit. The next geometry fix should approximate the curved path near periapsis or use a bounded precomputed trajectory profile; do not restore the full 80-step raymarch or the old disk-volume march.

No visual fix is accepted from source inspection alone. Preserve the current branch and A/B reference; keep the two-pass HDR→Post boundary and no-raymarch constraint.


## Controlled GPU A/B profile controls — 2026-12-01

The diagnostic Scene probe now accepts compile-time environment controls while preserving exact defaults:
- `GARG_DISK_HEIGHT_BASE` (default 0.10)
- `GARG_DISK_HEIGHT_SLOPE` (default 0.035)
- `GARG_ENABLE_ARTISTIC_RINGS` (default 1)

The shader receives the height macros at GLSL compile time. The probe executable receives the same height values and rejects a GARG1DMT file whose `height_base/height_slope` metadata does not match, preventing a false A/B where the material LUT was generated for one Gaussian height but the shader integrates another. Ring enable is a shader-only compile-time switch. The production/default image is unchanged when variables are unset.

For a controlled 25%-height profile, generate a matching material LUT:
```bash
python3 tools/generate_disk_material_lut.py \
  --output /tmp/garg1dmt-thin.g1d \
  --height-base 0.025 --height-slope 0.00875
```

With the same fixed deflection LUT, run three captures at identical camera/phase/scale/Post settings:
1. Baseline: no profile environment variables, existing default `/tmp/garg1dmt.g1d`.
2. Ring isolation: `GARG_ENABLE_ARTISTIC_RINGS=0`, same default material LUT.
3. Thin-disk isolation: `GARG_DISK_HEIGHT_BASE=0.025 GARG_DISK_HEIGHT_SLOPE=0.00875`, use `/tmp/garg1dmt-thin.g1d`.

Example live run:
```bash
GARG_DISK_HEIGHT_BASE=0.025 \
GARG_DISK_HEIGHT_SLOPE=0.00875 \
GARG_ENABLE_ARTISTIC_RINGS=1 \
bash tools/test_vulkan_scene_probe.sh \
  --seconds 20 --output HDMI-A-0 --scene-scale 100 \
  --deflection-lut /tmp/garg1dlt.g1d \
  --material-lut /tmp/garg1dmt-thin.g1d
```

This changes neither the deflection LUT nor the broken-ray path. Compare the lower-arc dark gap and bridge width. If thin H removes the merge, thickness is implicated. If ring-off removes it, the artistic halo is implicated. If neither changes it materially, proceed to lower-pixel intersection/path diagnostics; the two-segment orbit approximation becomes the leading candidate. The original gravitational/disk-volume raymarch remains disallowed.


## Verification — controlled disk/ring A/B tooling — 2026-12-01

Code-bearing HEAD `54de47e1a4a103c6357b746c738b54e89ffac36e` passed GitHub Actions run [#46726994140](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46726994140). The run passed static analysis, Python reference tests (including the new diagnostic-profile source test), C++ LUT reader, Vulkan LUT uploader compile, analytic GLSL and production Scene SPIR-V validation, descriptor/helper fixtures, native Xlib/Vulkan smoke builds, HDR extent, and the complete Scene→HDR→Post probe build.

The diagnostic shell runner now has one clean setup/compile/run sequence. It accepts `GARG_DISK_HEIGHT_BASE`, `GARG_DISK_HEIGHT_SLOPE`, and `GARG_ENABLE_ARTISTIC_RINGS`; all three Scene integrator callsites use the same height macros. The C++ probe checks the GARG1DMT header height against the same CLI values, and its synthetic smoke profile follows them too. Defaults remain H=0.10+0.035r with ring accents on. This is build/test verification only: no new RX 5600 XT A/B image has been captured yet.
