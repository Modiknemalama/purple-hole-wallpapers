# Shader pipeline and performance analysis

Status: legacy shader/source inventory plus diagnostic GPU timestamp measurements. The RX 5600 XT has measured the analytic diagnostic Scene shader and minimal/synthetic Post probes; no production Post benchmark or final-scene visual A/B has been run.

Reviewed scene revision: current `main` scene files at the time of this review (2026-11-29). Upstream runtime reference: `AzPepoze/linux-wallpaperengine` commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`.

## Executive decision

Keep two GPU passes for the first native Vulkan implementation:

1. Raymarch computes the scene into a floating-point intermediate image.
2. Post-process samples that image at displaced and neighboring coordinates, then applies final color/output transforms.

Do not merge the complete post shader into the raymarch shader as a presumed optimization. A large part of post-processing is spatial: chromatic aberration, glow, anamorphic streaks and optional radial rays sample the already-rendered image at multiple UVs. If these operations are moved into raymarch without changing their appearance, the renderer must evaluate the expensive raymarch at multiple displaced directions per output pixel. That can cost much more than the current texture fetches.

A selective fusion of pixel-local operations is worth evaluating after the baseline works. Preserve the two-pass reference path until measured comparisons prove a change is beneficial.

## What the current shaders actually do

### Raymarch pass

File: `scene/shaders/singularity/raymarch.frag`

- Integrates a gravitationally bent ray through the scene.
- The loop has a hard maximum of 160 iterations, while the current material sets `uSteps = 80`; normal execution therefore stops at 80 steps unless the ray exits/captures earlier.
- Each step may evaluate foreground volume, disk volume, dust, embers, jets and holographic rings. Most are guarded by uniforms.
- A mid-plane crossing calls `diskSample`; that function has a loop capped at 48 meteors and currently receives `uMeteors = 48`.
- Noise helpers include `pnoise` and four-octave `pfbm`. Disk density and volume effects use them repeatedly.
- The background calls `starfield(vd) + nebula(vd)`. The current material sets `uNebula = 0`, but `nebula(vd)` is still called and computes its noise before multiplying the result by `uNebula`. This is a strong, low-risk optimization candidate: guard the function call with `if (uNebula > epsilon)` and preserve the exact zero-nebula output.

Current material values include: `uSteps=80`, `uMeteors=48`, `uNebula=0`, `uJets=0`, `uHolo=0`, `uFg=0`, `uAtmo=0`, `uDust=0.03`, `uEmbers=0.06`, `uArcs=2`, `uGlitch=0.99`.

Do not assume that a disabled feature is free merely because its uniform is zero. Check whether the shader has an enclosing branch or computes the feature before multiplying by the uniform. Do not remove or simplify shader math until there is an image comparison.

### Post-process pass

File: `scene/shaders/singularity/post.frag`

With current material settings:

| Operation | Texture fetches per output fragment | Current setting |
|---|---:|---|
| RGB base sample for chromatic aberration | 3 | Always executed |
| Radial rays | 10 | Disabled: `uRays=0` |
| Glow | 8 | Enabled: `uGlow=1` |
| Anamorphic streaks | 16 | Enabled: `uAnam=0.16` |
| **Total** | **27** | Current configuration |

The 27 count is the number of shader texture sampling operations, not a count of physical VRAM transactions. Texture cache, filtering and locality affect actual memory traffic.

Other post operations are mostly arithmetic: glitch UV displacement, ripple/pulse distortion, radial shadow mask, scanline modulation, tear, vignette, tone mapping, gamma encoding, saturation and grain.

## Resolution: legacy upstream versus native Vulkan

The old upstream scene script defines `OUTPUT_SCALE = 0.55` and writes `uRes = (W*0.55, H*0.55)`. That uniform controls shader calculations such as aspect ratio and scanline/grain coordinates; it does not, by itself, allocate or resize a render target.

In the reviewed **legacy upstream effect chain**:
- effect-chain dimensions come from the engine's effect resolution;
- the named target size is derived from the effect-chain size and the pass render scale;
- `effect.json` declares `_rt_SingularityBH` with `scale: 1`;
- the second pass has no named render target and also renders at the effect-chain dimensions.

Therefore both legacy passes use the effect-chain resolution. This is a statement about the old upstream effect-chain implementation only.

The **current native Vulkan probe is different and already decouples the two extents**:
- `VulkanSceneRenderTargets::kRenderScalePercent` is currently 55;
- the Scene HDR target is derived from the output extent and is `1056x594` for a `1920x1080` output;
- `VulkanPresenter::recordClear` uses that smaller extent for Scene Render, then uses the full swapchain extent for Post;
- the Scene target is linear `VK_FORMAT_R16G16B16A16_SFLOAT`, and the Post pass samples it while rendering to the full-size swapchain.

Thus the current native path is a **55%-linear-resolution Scene pass followed by a 100%-resolution Post pass**. The Scene target contains 30.25% of the output pixel count. The current 55% value is a diagnostic starting point, not yet a visually accepted production setting.

Keep these values separate in all APIs and shaders:
- physical output/swapchain extent;
- Scene Render extent;
- any individual layer or bloom extent;
- shader uniforms describing the extent actually used by that pass.

Do not assume the old upstream effect-chain resolution rules apply to the native renderer, and do not overload a shader `uRes` uniform as the source of Vulkan image dimensions.

## Why full fusion is usually slower or visually different

The post shader does not only transform the current pixel. It samples neighboring or displaced coordinates:
- RGB channels use three slightly different UVs;
- glow samples eight surrounding offsets;
- anamorphic streaks sample sixteen horizontal offsets;
- optional radial rays sample ten positions toward the center.

A single raymarch invocation produces one ray's color. To reproduce these neighboring samples inside the raymarch shader, the implementation would have to:
1. run raymarch again for every offset (very expensive), or
2. approximate/drop the spatial effects (not equivalent), or
3. keep an intermediate image/texture (which is the current two-pass design).

The second pass is therefore not redundant. Its texture reads are generally much cheaper than rerunning the iterative ray integration and procedural noise.

## Selective fusion candidates

Potentially movable into the final section of raymarch, with no extra texture reads:
- radial shadow multiplier, if its screen-space coordinates are reproduced exactly;
- vignette;
- scanline modulation;
- tear overlay;
- final saturation/tone mapping/gamma/grain, subject to HDR/output ordering.

Potentially movable into ray generation:
- glitch UV displacement;
- ripple/pulse coordinate warp.

These coordinate warps can be applied before constructing the ray direction, but exact equivalence must be checked. They change which ray is traced, while the original post pass resamples an already-rendered image. Interpolation and screen-space calculations can differ.

Keep in post for now:
- chromatic aberration;
- glow;
- anamorphic streaks;
- radial rays if enabled.

These are inherently based on neighboring image samples in the current implementation.

Important color rule: the raymarch target must remain linear HDR (planned `VK_FORMAT_R16G16B16A16_SFLOAT`). Do not apply gamma encoding in the HDR pass and then gamma encode again in post. If some final color operations are moved, define one explicit linear-to-display conversion point.

## Recommended optimization order

1. **Establish the exact baseline.** Capture the same scene, resolution, settings and camera state. Record frame time and GPU time for each pass if available.
2. **Remove provably unused work.** First candidate: skip `nebula(vd)` when `uNebula == 0`. Verify pixel output against the baseline.
3. **Profile raymarch independently.** Measure GPU duration; inspect whether 80 iterations, disk sampling, meteor loop or procedural noise dominates.
4. **Profile post independently.** Current enabled sampling is 27 fetch operations per fragment. Measure the pass before reducing taps.
5. **Test reduced-tap variants behind a switch.** For example, compare 8 to 4 glow taps and 16 to 8 anamorphic taps. Do not replace the reference shader until image quality and GPU timing are compared.
6. **Test selective pixel-local fusion.** Move one operation at a time; compare captures and timing.
7. **Only then consider structural changes.** Keep the original two-pass implementation available as a reference path until the optimized path is validated.

## Benchmark matrix

Use identical output and effect extents and fixed scene time/camera state. Compare at least:
- baseline two-pass;
- nebula-call guard only;
- glow tap reduction only;
- anamorphic tap reduction only;
- selective pixel-local fusion;
- combined best variants.

Record:
- GPU time for raymarch and post separately;
- total GPU frame time;
- CPU frame time and present wait;
- FPS/frame-time percentiles, not only average FPS;
- visual differences (especially glow shape, streak length, chromatic fringe, shadow edge, grain and scanlines).

Do not infer performance from source operation counts alone. The RX 5600 XT/RADV system is the required runtime test target, and no performance improvement is confirmed until measured there.

## Current conclusion

- Keep two passes for the initial native Vulkan renderer.
- Do not rerun raymarch to eliminate the post texture.
- Investigate the unconditional nebula calculation first.
- Optimize post texture taps only after per-pass GPU profiling.
- Treat selective fusion as a visual/performance experiment, not an architectural prerequisite.
- Preserve the original shaders as the reference implementation.

## Status after analytic Scene Render approval (2026-11-29)

The raymarch-specific optimization inventory above describes the legacy reference shader only. It must not be interpreted as a plan to restore runtime raymarching for disk thickness or lensing. The user explicitly disabled the old volume branch to avoid artifacts.

The target Scene Render is now the analytic path described in docs/ANALYTIC_LENSING_DISK.md: 1D impact-parameter deflection LUT, a two-segment bent-ray approximation, analytic annulus intersections and Gaussian column-density integration. Keep the two-pass HDR/post architecture and measure Scene Render and post independently.

Do not spend implementation effort on optimizing the old uSteps loop as the target renderer. Keep it available for visual A/B reference until the analytic path passes quality and performance checks.

## Native analytic shader optimization review — 2026-12-01

This section supersedes the older raymarch-only optimization checklist for the target native renderer. The old shader remains a visual reference; **do not restore its runtime raymarch loop for lensing or disk thickness**.

### Current native Scene shader: static hot-spot audit

Files reviewed on `work/native-lut-binary-loader`:
- `scene/shaders/singularity/scene_analytic.frag`
- `scene/shaders/singularity/analytic_disk.glsl`
- `scene/shaders/singularity/analytic_disk_quadrature.glsl`
- `src/app/graphics/vulkan/vulkan_scene_render_targets.cpp`
- `src/app/graphics/vulkan/vulkan_presenter.cpp`

The target shader is a full-screen fragment shader with a 1D deflection LUT, a bounded broken-ray approximation, analytic annulus intersections and Gaussian-coordinate disk integration. It is not the old 80-step raymarch. The integration has bounded but nested control flow: up to two annulus intervals per straight leg, up to 12 radial bands per interval, up to four radial subdivisions per band, and either a three-node shallow quadrature or a bounded steep-path quadrature. The code can take different paths per pixel, so the static upper bounds are not a substitute for measuring the real distribution.

Concrete candidates visible in the current source:

1. `scene_analytic.frag` calls `gargImpactParameter` before the capture test, then `gargBuildBrokenRay` computes it again. The helper also computes an unscaled axis rotation for `outgoingDirection`; the caller subsequently calculates the scaled rotation from the original ray direction and overwrites that result. This is redundant math, **not two sequential bends**. Refactor the helper contract so impact and the unrotated bend axis/angle are computed once, then apply the chosen lens scale once. Verify the capture boundary and output against the current CPU reference corpus.
2. Camera forward/right/up vectors and the screen roll are frame constants, but the fragment shader normalizes the camera basis and evaluates roll sine/cosine per fragment. Precompute the basis and roll transform on the CPU and pass them in the frame UBO. Keep per-pixel direction normalization where it is mathematically required.
3. `gargBuildRadialBandCuts` collects up to 13 cuts and insertion-sorts them for each interval. Inspect the compiled shader's register pressure and instruction timing before replacing the sort. A specialized ordering based on the closest-approach split may be possible, but it must preserve all zero/one/two-crossing and coincident-boundary cases.
4. `gargAccumulateDiskNode` repeatedly samples the radial material LUT with two `texelFetch` operations and a manual interpolation. If the device reports linear-filter support for the selected LUT format, compare one correctly texel-centred linear sample against the two-fetch version. Keep the CPU interpolation corpus as the numerical oracle.
5. The background currently evaluates nested trigonometric functions, exponentials and hash-based star logic per Scene fragment. Separate smooth nebula from point-like stars only if a split-resolution test demonstrates a benefit and the deflected-coordinate mapping remains correct.
6. The analytic path uses `sqrt`, `exp`, `log`, `sin` and `cos`; some are in hot per-pixel or per-node code. The AMD RDNA guide warns that transcendental instructions can be relatively throughput-limited and that arc functions such as `atan`/`acos` can be expensive. Do not replace them with approximations by inspection alone: first find the hot instruction range in RGA/RGP, then validate error and image quality.

### Measurement and analysis procedure

1. Add four asynchronous timestamp queries per frame slot: Scene start/end and Post start/end. Read a slot only after its frame fence signals; reuse its queries only after that fence. Convert ticks with `timestampPeriod`, mask/wrap using the graphics queue family's `timestampValidBits`, discard warm-up frames, and report sample count plus median/P95/max. Do not wait for the device idle every frame.
2. Run with the **real generated and decoded LUT files**, not the synthetic 16-entry tables used by the current diagnostic smoke. Fix camera, phase and output extent for repeatable comparisons.
3. Measure Scene at 55%, 65%, 70%, 75%, 80% and 100% linear scale while keeping Post at 100%. Record GPU milliseconds for each pass and compare captures. The 55% probe is a baseline point, not a quality target.
4. Use Radeon GPU Analyzer (RGA) to inspect the Navi/RDNA shader ISA, VGPR allocation, live-register peaks and scratch/spills. Use Radeon GPU Profiler (RGP), when available in the target Linux setup, to inspect real GPU timings, wave occupancy, instruction hot spots, cache behavior and stalls. `amdgpu_top` remains useful for global activity but cannot attribute load to Scene versus Post.
5. Change one item at a time: duplicate-math removal, CPU-precomputed camera transforms, cut-generation/sort, LUT sampling, then selected transcendentals. For every change compare GPU time and deterministic output. Optimize the legacy reference shader only when an A/B reference requires it.

### Layer resolution plan for a 1920x1080 output

The values below are **starting ranges to test**, not accepted final settings. Scale is linear in both axes; 50% means 960x540 and 25% means 480x270.

| Layer | Suggested initial resolution | Suggested attachment/data format | Reason and constraints |
|---|---:|---|---|
| Analytic black-hole lensing, shadow edge, smooth disk core and primary photon ring | 70–80% Scene target; retain 55% as the lower benchmark | `RGBA16F` linear HDR (64 bits/pixel) | The silhouette and disk edge are high-contrast. Keep enough samples to avoid stair-stepping; compare 70/75/80/100% before selecting the default. |
| Broad nebula/cloud haze | 25–50% per axis, only if split into its own pass/texture | `VK_FORMAT_B10G11R11_UFLOAT_PACK32` (32 bits/pixel) for positive RGB without alpha, or `RGBA16F` if alpha is needed | Low-frequency content tolerates upsampling. Sample it using the correctly deflected background direction. Do not add a separate pass unless its reduced shading cost exceeds the extra pass/sample cost. |
| Tiny stars and sharp point sources | 100% overlay, or analytic full-resolution contribution in the final composite | `R8_UNORM` mask/coverage (8 bits/pixel) plus HDR colour in the Scene/Post composite; use `R16_SFLOAT` if the mask itself stores HDR intensity | Low-resolution star masks can drop or alias single-pixel stars. Preserve lens mapping; a cheap antialiased procedural star contribution may be preferable to another full-size target. |
| Disk filaments, sharp arcs, meteors, holographic rings and other thin detail | Scene resolution at 70–100%; use a 100% overlay only for genuinely sub-pixel lines | Draw directly into the Scene HDR target where possible; `R8_UNORM` coverage mask if separately required | Thin lines and sparks are high-frequency. Their blurred glow may be low resolution, but the luminous source/core should remain sharp. Avoid a separate target for every detail layer. |
| Soft glow / bloom halo | 25% per axis (480x270), with a 50% level if the halo needs more shape detail | `VK_FORMAT_B10G11R11_UFLOAT_PACK32` when positive RGB is enough; otherwise `RGBA16F` | Downsample the linear HDR source, blur/build a small pyramid, then composite in full-resolution Post. This can replace many full-resolution glow taps if visual A/B confirms the same look. |
| Horizontal anamorphic streak | Start with 50% 2D resolution; if vertical sharpness matters, test full width × 50% height | Positive-RGB packed float or `RGBA16F` | The streak is horizontally elongated. An anisotropic target is a candidate, not an assumed win; compare against the existing full-resolution 16-sample implementation. |
| Final chromatic aberration, glitch/ripple warp, vignette, scanlines, grain, tone mapping and output conversion | 100% output resolution | Swapchain `B8G8R8A8_UNORM` (8 bits/channel, 32 bits/pixel) | These effects are tied to final pixel coordinates. Apply output transfer/gamma exactly once; add subtle final dithering if gradients band. Keep spatial sampling in Post rather than rerunning the Scene shader. |
| Optional broad jet/atmosphere haze | 25–50% per axis if later approved as a stylized overlay | `RGBA16F` for HDR compositing, or positive-RGB packed float when alpha is unnecessary | This is optional visual work only. Do not restore volumetric raymarching or use it to implement disk thickness. |

Practical rule: render **the sharp source at high enough resolution, then its soft halo at lower resolution**. Low-resolution glow does not require low-resolution arcs, ring edges or star cores. If a layer is cheap when calculated in the existing Scene/Post shader, fusing it there may be faster than creating a new image and pass.

### Pixel-format and precision policy

- Keep the current Scene attachment as `VK_FORMAT_R16G16B16A16_SFLOAT` for the first visual baseline. It is four 16-bit floating channels (64 bits/pixel, 8 bytes/pixel), linear HDR, filterable and already exercised by the target-device diagnostic path.
- Consider `VK_FORMAT_B10G11R11_UFLOAT_PACK32` for opaque positive-RGB intermediates such as bloom. It is 32 bits/pixel and has no alpha or negative values; query `COLOR_ATTACHMENT`, `SAMPLED_IMAGE` and linear-filter support on the physical device before use. Do not assume format features from the Vulkan version alone.
- Use `R8_UNORM` for masks/coverage, `R16_SFLOAT` for scalar HDR masks, and `R16G16_SFLOAT` for signed two-component vector data only where their quantization error is acceptable and the exact attachment/sample features are supported.
- Keep the deflection LUT in `R32_SFLOAT` and the material LUT in `R32G32B32A32_SFLOAT` initially. Their memory footprint is tiny compared with full-screen targets, and preserving the near-critical deflection and integrated source/extinction precision is more valuable than saving a few KiB. Consider FP16 LUT storage only after comparing quantized values against the CPU reference corpus.
- Keep the 80-byte Scene UBO in FP32. It is small, and lens-domain, impact-parameter and quadrature calculations are precision-sensitive.
- Keep the final SDR swapchain at 8 bits per channel unless a real 10-bit surface/display path is verified. For the current UNORM output, the shader owns the linear-to-display conversion; if an sRGB attachment is selected instead, avoid applying a second gamma conversion.
- No depth attachment is needed for the current fullscreen analytic renderer: it has no depth-tested scene geometry.

Important distinction: an `RGBA16F` render target does **not** make GLSL `float` calculations FP16. Vulkan 1.2's `shaderFloat16` arithmetic feature is optional and must be queried and enabled. The current `VulkanContext` does not yet query or enable that feature. Continue using FP32 for lens geometry, impact parameters, radial roots, optical depth, quadrature and radiance accumulation. If FP16 arithmetic is investigated later, isolate it to well-bounded colour/post blocks and avoid repeated FP16↔FP32 conversions. Keep a complete FP32 path.

### Estimated Scene HDR memory at 1920x1080

The following estimates are unpadded texel storage for `RGBA16F` (8 bytes/pixel), excluding allocation alignment/metadata, swapchain images and any other intermediates:

| Scene scale | Scene extent | Pixels vs output | One target | Two frame-slot targets |
|---:|---:|---:|---:|---:|
| 55% | 1056x594 | 30.25% | 4.79 MiB | 9.57 MiB |
| 65% | 1248x702 | 42.25% | 6.68 MiB | 13.37 MiB |
| 70% | 1344x756 | 49.00% | 7.75 MiB | 15.50 MiB |
| 75% | 1440x810 | 56.25% | 8.90 MiB | 17.80 MiB |
| 80% | 1536x864 | 64.00% | 10.13 MiB | 20.25 MiB |
| 100% | 1920x1080 | 100.00% | 15.82 MiB | 31.64 MiB |

A 25%-linear-resolution `RGBA16F` bloom image is about 0.99 MiB; a 50%-linear-resolution image is about 3.95 MiB (7.91 MiB for two frame-slot images). These are small relative to the RX 5600 XT's 6 GB VRAM, but full-screen read/write bandwidth and shader execution still need measurement.

### External references reviewed

- AMD, [RDNA Performance Guide](https://gpuopen.com/learn/rdna-performance-guide/) (2023-03-22): transcendental/arc function costs, VGPR pressure, memory traffic and resource-format recommendations.
- AMD, [Occupancy explained](https://gpuopen.com/learn/occupancy-explained/) (2023-12-20; updated 2024-06-26): theoretical versus measured occupancy, VGPR/LDS limits and register spilling.
- AMD, [First Steps When Implementing FP16](https://gpuopen.com/learn/first-steps-implementing-fp16/) (2018-04-20): FP16 can reduce register use, but conversion overhead and mixed-precision boundaries can erase the gain.
- AMD, [Radeon GPU Analyzer](https://gpuopen.com/rga/) and [Radeon GPU Profiler](https://gpuopen.com/rgp/): offline ISA/resource inspection and runtime GPU timing/occupancy analysis.
- Khronos, [Vulkan timestamp queries](https://docs.vulkan.org/spec/latest/chapters/queries.html): asynchronous query results, queue timestamp-valid bits and timestamp-period conversion.
- Khronos, [Vulkan formats](https://docs.vulkan.org/spec/latest/chapters/formats.html) and [format properties](https://docs.vulkan.org/refpages/latest/refpages/source/VkFormatProperties.html): component/storage sizes and per-device image feature checks.
- Khronos, [shader features](https://docs.vulkan.org/guide/latest/extensions/shader_features.html) and [Vulkan 1.2 feature definitions](https://docs.vulkan.org/spec/latest/chapters/features.html): `shaderFloat16` is an optional device feature, not implied by Vulkan 1.2.

These recommendations are source-level design guidance. No new scene-resolution comparison, RGA shader analysis, RGP capture or visual acceptance is claimed by this document update.
