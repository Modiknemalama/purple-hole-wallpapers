# Shader pipeline and performance analysis

Status: source-level analysis only. No GPU measurements or visual A/B tests have been run.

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

## Resolution: an important distinction

The scene script defines `OUTPUT_SCALE = 0.55` and writes `uRes = (W*0.55, H*0.55)`. This uniform controls shader calculations such as aspect ratio and scanline/grain coordinates; it does not, by itself, allocate or resize a render target.

In the reviewed upstream code:
- effect-chain dimensions come from the engine's effect resolution;
- the named target size is derived from the effect-chain size and the pass render scale;
- the scene's `effect.json` declares `_rt_SingularityBH` with `scale: 1`;
- the second pass has no named render target and renders at the effect-chain dimensions as well.

Therefore both passes use the effect-chain resolution. With an effect resolution of 1056x594, both passes render at 1056x594; the finished layer is then composed/scaled to the physical output. Do not describe this as a 1056x594 raymarch followed by a 1920x1080 post pass. Confirm the actual runtime effect resolution from the launch configuration/log before recording a measured target size.

The native renderer should represent these dimensions explicitly:
- physical output/swapchain extent;
- effect/render extent;
- scale factor between them.

Do not overload the shader `uRes` uniform as the source of Vulkan image dimensions.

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