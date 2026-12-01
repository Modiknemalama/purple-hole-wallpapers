# CHAT HANDOFF — Purple Hole Wallpapers

## Current checkpoint — 2026-12-01

### Remote review state

- Active development PR: [#5 — add analytic LUT data and native Vulkan upload](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/5).
- Base: `integration/upstream-azpepoze-dbc43d6`, original base checkpoint `8d1e70afa945bb88433710129db0fe86a874303d`.
- Head branch: `work/native-lut-binary-loader`. PR #5 remains Draft and is not merged; the integration branch has not been modified by this work.
- The branch selectively ports compatible analytic lensing/disk improvements from divergent PR #2. Do not merge PR #2 wholesale.
- The user ran the live descriptor-enabled frame-loop on local source through commit `54918d9), then ran the diagnostic shader-sampling test on that source. The remote branch received a later no-op resize-event filter and documentation updates; check the current CI/head before requesting another local pull.

### Target machine and confirmed GPU milestones

- Linux Mint 22.3 Cinnamon/X11, display `:0`, output HDMI-A-0 at 1920×1080.
- AMD Radeon RX 5600 XT (RADV NAVI10), Mesa 25.2.8; device API 1.4.318.
- `VK_LAYER_KHRONOS_validation` is available. Synchronization Validation is enabled with `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`.

**1) LUT upload and descriptor setup passed on target GPU.** The 10-second descriptor-enabled frame-loop test reported:

| Measurement | Result |
|---|---:|
| Deflection image | `R32_SFLOAT`, 16 texels, uploaded |
| Material image | `R32G32B32A32_SFLOAT`, 16 texels, uploaded |
| Descriptor sets | 2 created |
| Per-frame UBO writes | 2 completed |
| Presented frames | 604 |
| Swapchain recreations | 0 |
| Validation errors / warnings | 0 / 0 |

This confirms image upload/layout transition, descriptor creation, and per-slot UBO preparation. It did not by itself prove shader sampling.

**2) Descriptor-backed fragment shader sampling passed on target GPU.** The user then ran `tools/test_vulkan_scene_probe.sh --seconds 10 --output HDMI-A-0` with Synchronization Validation. The log reported both shader stages compiled and SPIR-V validated, both LUT images uploaded, descriptor sets/UBOs created, graphics pipeline bound, and:

| Measurement | Result |
|---|---:|
| GPU | AMD Radeon RX 5600 XT (RADV NAVI10) |
| Swapchain | 1920×1080, B8G8R8A8_UNORM |
| Presented frames | 608 |
| Swapchain recreations | 2 |
| X11 resize events | 2 |
| Validation errors / warnings | 0 / 0 |
| Harness result | passed |

The two logged ConfigureNotify events had the same 1920×1080 extent as the swapchain. The diagnostic harness initially treated every `Resized` event as a real resize, so it unnecessarily recreated the swapchain twice. Commit `5fb60bc` fixes this by ignoring no-op ConfigureNotify events. GitHub Actions run [#91](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46643781750) passed all checks with this fix included.

### Interpreting the diagnostic image

The user reported a black circle on a blue background. This is consistent with the current probe shader and is not a failure:

- Pixels with `impact <= bCritical` take the capture branch and output near-black.
- The surrounding background uses the synthetic disk material table, whose repeated entries are `{K, S0.r, S0.g, S0.b} = {0.25, 0.12, 0.20, 0.35}). The deflection fixture contains small synthetic values from 0 to 0.015 radians. The shader's intentionally dim material/deflection false-color formula therefore looks blue.
- The probe is specifically a descriptor/sampler execution test. It samples both LUTs with `texelFetch` through `gargSampleDeflectionLut` and `gargSampleDiskMaterialLut`, but it does not calculate disk annulus coverage or render a visible accretion disk. It is not expected to resemble the final wallpaper.

### Implementation on work/native-lut-binary-loader

CPU and upload path:
- `src/app/graphics/vulkan/lut_binary.h/.cpp`: strict little-endian v1 decoders and filesystem readers for `GARG1DLT` (72-byte header + float32 samples) and `GARG1DMT` (88-byte header + RGBA32F samples).
- `src/app/graphics/vulkan/vulkan_lut_textures.h/.cpp`: validates physical-device format/extent support, allocates device-local 1D images, stages payloads, transitions to `SHADER_READ_ONLY_OPTIMAL`, and owns image views plus a shared nearest/clamp sampler.
- `src/app/graphics/vulkan/scene_render_ubo.h/.glsl`: five 16-byte `vec4` fields, fixed 80-byte std140 ABI with C++ offset assertions.
- `src/app/graphics/vulkan/vulkan_scene_descriptors.h/.cpp`: descriptor set 0 binding 0 per-frame UBO; binding 1 deflection `sampler1D`; binding 2 disk-material `sampler1D`. Two independent descriptor sets and persistently mapped UBOs match the two presenter frame slots.
- `src/app/graphics/vulkan/vulkan_scene_probe_pipeline.h/.cpp`: diagnostic-only fullscreen graphics pipeline owner using a borrowed render pass and descriptor-set layout.
- `tests/vulkan_scene_probe_smoke.cpp` and `tools/test_vulkan_scene_probe.sh`: opt-in live GPU sampling test. Default script execution compiles both shaders, validates SPIR-V, and builds the harness; passing arguments runs it and temporarily covers the selected output.
- `VulkanPresenter` can optionally bind the diagnostic pipeline and select the descriptor set matching its current frame slot. Normal frame-loop behavior remains clear-only unless explicitly attached.

### CI evidence

- Run [#78](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46639496030) passed the descriptor owner, existing LUT/shader tests and continuous frame-loop harness before the sampling probe was added.
- Run [#86](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46642387290) passed all checks including compilation of the new probe harness and both probe shader SPIR-V validations. This run covered commit `54918d9).
- The subsequent no-op resize-event filter and documentation updates are newer than run #86; fetch the latest run for the current PR head before claiming them CI-verified.
- CI does not build the complete `linux-wallpaperengine` application target.

### Next actions

1. Confirm CI for the no-op ConfigureNotify filter and latest docs.
2. Do not repeat the upload/descriptor/sampling target tests as generic progress: all three stages have target-device evidence with zero validation messages.
3. Proceed to the production native graphics path: allocate per-frame linear HDR `RGBA16F` Scene Render images/views/framebuffers, followed by a separate Post-processing pass to the swapchain. Ensure render-pass dependencies and per-frame synchronization are explicit.
4. Production Scene Render must calculate analytic camera rays, critical capture, broken-ray approximation, annulus intersections, Gaussian-coordinate quadrature, material LUT sampling and directional source integration. Keep transmittance continuous across both bent-ray legs. Do not re-enable volumetric raymarch to obtain disk thickness.
5. Keep generated LUT binary file loading and validation separate from this synthetic smoke; integrate production assets after the actual runtime parameter block and file paths are fixed.
6. Integrate native context/platform/resource owners into the existing application lifecycle only after their interfaces are stable; then remove Sokol/Slang/audio and unused universal runtime features in controlled stages.

### Do not repeat

- Legacy resize/recreation before present fences already passed: 1920×1080 → 1680×1050 → 1920×1080, 3587 presents, 2 recreations, 2 X11 resize events, 2 RandR events; a separate SyncVal resize run reported 3583 frames, 2 recreations and 0 validation errors/warnings.
- Present-fence static-extent runs already passed: 1805 frames/30 seconds and 3604 frames/60 seconds twice, all 0 recreations and 0 validation errors/warnings.
- The only older WSI lifecycle gap is a real resize/recreation with `VK_EXT_swapchain_maintenance1` present fences enabled. It is separate from the newly accepted LUT upload check; perform at most one dedicated run if needed.
- Do not repeat static presenter tests as generic progress. Targeted shader sampling and descriptor lifetime are the current validation work.

## Project goal

- Repository: https://github.com/Modiknemalama/purple-hole-wallpapers
- Product: a specialized, self-contained application for the single GARGANTUA-Δ9 scene.
- It is a fork based on AzPepoze/linux-wallpaperengine, not a separate launcher and not an unrelated greenfield rewrite.
- Final graphics/window path: direct Vulkan 1.2 + Xlib/XRandR; XInput2 only for the global click pulse if retained.
- Sokol App/GFX is excluded from the final runtime.
- Keep xmake initially; compile fixed GLSL stages to SPIR-V at build time.
- No audio now or in the future.

## Git state — do not confuse local and remote

Pinned upstream:
- Repository: https://github.com/AzPepoze/linux-wallpaperengine
- Commit: `dbc43d6447609a8845817fe0d5fb5bc473bee625`

User-confirmed local integration:
- Local target clone: `~/src/purple-hole-wallpapers`
- Local branch: `integration/upstream-azpepoze-dbc43d6`
- Import merge commit: `b2cc18fec415a054c7aced032fa503cf2ba583a8`
- First parent: target history `f1e5faa80600da4e162cfe0508ecb5c210dad42c`
- Second parent: pinned upstream `dbc43d6447609a8845817fe0d5fb5bc473bee625`
- User verified `git merge-base HEAD dbc43d6447609a8845817fe0d5fb5bc473bee625` returns the pinned upstream SHA.
- Import commit staged 497 added files, 0 modified and 0 deleted target files. Required project docs, scene files, upstream `src/app/main.cpp`, `xmake.lua`, `LICENSE` and `.gitmodules` were present. No unresolved conflicts or staged deletions.
- README conflict was resolved in favor of the target README.
- The integration branch is published on GitHub. Its imported upstream merge commit is reachable from `integration/upstream-azpepoze-dbc43d6`; public `main` remains a separate branch.
- Public remote `main` was checked on 2026-11-29 at `1051921bcd5eba3c98f37eebea020ad4b6ee693d`. It contains docs and scene assets, but no imported upstream `src/`, `xmake.lua` or full `third_party/` tree. Re-check the live branch before work.
- Python cache directories are ignored by `.gitignore`; verify the live local status before making source changes.
- Keep changes on the integration branch and use normal fast-forward pulls/pushes; never force-push or overwrite a branch that has moved.

## Source and provenance

- Correct upstream is AzPepoze/linux-wallpaperengine, C++20/Sokol/xmake. Do not confuse it with Almamu/linux-wallpaperengine (different CMake/OpenGL project).
- Gargantua-Delta9 PR #1: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1, head `34bac7b1662ef22ba31f9f7e76cb706983fb34d7`. It is a scene patch reference, not the complete engine.
- Preserve GPL-3.0 and third-party notices. Do not copy PR audio remnants, `scene.pkg` or `sounds/gargantua-ambient.wav`.
- The imported upstream Wayland gitlink is `third_party/wlr-protocols`; it was not initialized. Initial product target is X11-only.

## Confirmed architecture decisions

- Direct Vulkan 1.2 + Xlib surface; XRandR for output geometry/selection.
- No Sokol App/GFX, Slang runtime, QuickJS, miniaudio/audio, FFmpeg/VA-API/video, Qt WebEngine, MPRIS, generic scene/layer/effect runtime, PKG/VFS, Wayland in the initial target, SDL/GLFW, VMA/vk-bootstrap/Volk/Vulkan-Hpp unless evidence changes a decision.
- Keep xmake initially; explicitly enumerate target sources instead of globbing the whole upstream tree.
- Build GLSL 450 to SPIR-V with glslangValidator; use spirv-val in build/test workflows.
- Fixed scene pipeline remains two passes: Scene Render into linear HDR RGBA16F intermediate, then post-process to SDR swapchain. The existing raymarch shader is a legacy visual reference; the approved target Scene Render uses 1D lensing LUT + analytic disk integration without runtime raymarching.
- Keep two frames in flight and per-frame intermediate resources to avoid read/write overlap.
- Preserve scene math, timing, camera, pointer parallax and 1.6-second click pulse during API port.
- Pause only when the active window has BOTH `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`. Do not substitute fullscreen and do not scan all stacked windows.

## Scene/shader findings

Files:
- `scene/shaders/singularity/raymarch.frag`
- `scene/shaders/singularity/post.frag`
- `scene/effects/singularity/effect.json`
- `scene/materials/singularity/raymarch.json`
- `scene/materials/singularity/post.json`
- `scene/scene.json`

Raymarch:
- Main loop cap 160, current `uSteps=80`.
- `diskSample` meteor loop cap/current value 48.
- Procedural `pnoise`/four-octave `pfbm` are used in disk/volume/background.
- Current `uNebula=0`, but `nebula(vd)` is still called unconditionally and computes noise before multiplying by zero. Guarding this call is the first source-level optimization candidate; verify pixel equivalence.
- Current settings also disable jets, holographic rings, foreground volume and atmosphere via zero uniforms; check branch guards before assuming disabled work is free.

Post:
- 3 base RGB texture samples for chromatic aberration.
- 10 radial-ray samples, currently disabled (`uRays=0`).
- 8 glow samples, enabled (`uGlow=1`).
- 16 anamorphic streak samples, enabled (`uAnam=0.16`).
- Current nominal count: 27 texture sampling operations per fragment, not 27 guaranteed physical VRAM transactions.
- Also performs glitch/ripple coordinate warps, radial shadow, scanlines, tear, vignette, tone/color transform, gamma and grain.

Performance decision:
- Do NOT merge the whole post shader into Scene Render by default. Spatial effects need neighboring/displaced samples of the completed image. Reproducing them in the first pass would require extra scene evaluations or would change/drop effects.
- Keep two passes for the native renderer. Profile Scene Render and post separately.
- Evaluate selective fusion only for pixel-local operations (shadow/vignette/scanline/tear/final color/grain) or coordinate warps after exact coordinate mapping is understood.
- Keep chromatic aberration, glow and anamorphic streaks in post initially.
- Legacy-reference-only optimization candidate: skip `nebula(vd)` when `uNebula == 0`; this is not part of the target analytic Scene Render.
- Do not reduce glow/anamorphic taps until GPU timing and image A/B comparison exist.
- Detailed analysis: `docs/SHADER_PIPELINE_OPTIMIZATION.md`.

## Resolution correction — important

- Scene script uses `OUTPUT_SCALE = 0.55` and sets `uRes = (W*0.55, H*0.55)`. This uniform does not allocate/resize Vulkan images.
- Upstream effect-chain dimensions come from the engine effect resolution. The named target `_rt_SingularityBH` is configured with `scale: 1`; its pass render scale is derived from this target scale. The second pass without a named target renders at the effect-chain dimensions too.
- Thus both passes use the effect-chain resolution. If launch effect resolution is 1056×594, both passes render at 1056×594; final layer composition scales to the physical desktop output.
- Do not state that Scene Render is 1056×594 while post is 1920×1080; both passes use the effect-chain extent.
- The exact launch effect resolution and native baseline screenshot/FPS are still unverified. Keep physical output extent, effect extent and shader `uRes` as separate values in the native design.

## Workstation and unverified runtime facts

- Linux Mint Cinnamon X11.
- AMD Radeon RX 5600 XT / RADV NAVI10.
- Previously used output: HDMI-A-0, 1920×1080.
- Earlier xwininfo confirmed an old renderer window at 1920×1080. A native PNG capture was not confirmed.
- The Vulkan/Xlib smoke harness builds and runs on the target GPU, and VK_LAYER_KHRONOS_validation plus Synchronization Validation have been exercised as recorded above.
- The complete application build, production Scene Render/Post integration, native scene screenshot/A/B comparison, GPU timestamp timings and final-scene performance baseline remain unverified.
- Do not treat the smoke harness’s approximately 60 accepted presents per second as a final-scene performance benchmark.

## Analytic lensing / disk prototype — merged into integration branch; production runtime pending

User clarification (2026-11-29): the old disk volume was deliberately disabled at `uThick=0.01` to avoid artifacts. Do not re-enable the old volume branch and do not restore runtime raymarching for disk thickness. The approved target is analytic disk thickness integrated along a 1D-LUT-bent path.

### Integration status

- The prototype source originated on `work/analytic-lensing-disk-prototype`, created from public main `1051921bcd5eba3c98f37eebea020ad4b6ee693d`. That separate prototype branch is still not the product branch and is not merged into public `main`.
- Its changes **are already merged into** `integration/upstream-azpepoze-dbc43d6` by merge commit `58efff82d7360cab01fd3e86f5e2c1b7019f6707` (first parent: upstream source-import merge `b2cc18fec415a054c7aced032fa503cf2ba583a8`). Do not fetch/re-merge the prototype branch as a pending task.
- Integrated files include `docs/ANALYTIC_LENSING_DISK.md`, `tools/generate_deflection_lut.py`, numerical tests, and `scene/shaders/singularity/analytic_disk.glsl`.
- `tools/tests/shaders/analytic_disk_compile.frag` is a compile-only GLSL 450 fixture that includes the helper. CI installs glslang/spirv-tools and runs `xmake validate-shaders`; this checks the helper call graph in the fixture, not a production Scene Render shader.
- The original prototype implementation commit was `ff45e989aae3926b2c60c43317cefa038565dd01`; it is included in the merge history.

### Verified prototype properties and limitations

- The initial Python reference suite had 11 tests (5 LUT tests + 6 analytic disk math tests); CI now runs the repository Python test discovery.
- The default LUT is 2048 float32 samples. Its 72-byte header plus 8192-byte payload produces an 8264-byte file.
- The documented numerical spot checks found less than 1e-7 rad difference between the tested 512- and 2048-step quadrature runs, and less than 0.001 rad maximum interpolation error in the 1000-point sweep.
- The 1D LUT stores total deflection angle versus impact parameter for an observer radius near 24M. It does not store the full geodesic `r(phi)`; the initial path is a two-segment thin-lens/broken-ray approximation. If far-side lensing is inadequate, evaluate a 2D trajectory LUT, not runtime raymarching.

### Remaining renderer integration

The helper and generator are present in the integration branch, but the analytic path is not yet wired into the production Vulkan renderer. There is no confirmed runtime LUT loading, final Scene Render shader/descriptor contract, target-device scene image, A/B acceptance, or per-pass GPU timing.

Next tasks:

1. Re-check the user's local `~/src/purple-hole-wallpapers` status and HEAD; preserve uncommitted changes and diagnostics in `~/src/linux-wallpaperengine`.
2. Continue from the already-merged helper and compile fixture. Do not re-import or re-merge `work/analytic-lensing-disk-prototype`.
3. Design the production Vulkan GLSL 450 Scene Render fragment shader and its UBO/descriptor contract; keep the compile fixture as a small isolated regression test.
4. Implement binary LUT loading for the `GARG1DLT` format, validate header/range/camera-radius assumptions, and check sampled-image format support.
5. Connect impact-parameter calculation, the broken-ray path, analytic annulus intervals, Gaussian column integration and optical-depth compositing in the production shader.
6. Build per-frame RGBA16F Scene Render targets and keep the Post-processing pass separate.
7. Preserve the old raymarch render as a reference; run fixed-time/camera A/B screenshots and per-pass GPU timestamp measurements on the RX 5600 XT.
8. Only after visual/performance acceptance, switch the target Scene Render path; do not re-enable volumetric raymarching for disk thickness.

## Workflow rules

- Read `AGENTS.md`, this file, `DEVELOPMENT_PLAN.md`, `DEPENDENCY_AUDIT.md` and the relevant skill before editing.
- Always re-check the live branch and fresh file SHA before GitHub edits.
- Keep source import, baseline build, Vulkan renderer, shader optimization and dependency removal as separate commits.
- Do not run destructive Git commands in `~/src/linux-wallpaperengine`; it contains user diagnostic changes.
- Never claim unperformed builds, captures, benchmarks or tests.


## Development branch checkpoint — 2026-12-01 — CPU LUT, Vulkan upload and descriptors

The review branch is `work/native-lut-binary-loader`, based directly on integration. PR #5 remains a draft. Do not describe it as merged.

### Analytic prototype changes ported selectively

PR #2's history diverges substantially from integration (99 commits ahead / 794 behind at the comparison checkpoint), so compatible changes were ported by file rather than merging that branch. The port contains:
- Scene-compatible deflection LUT defaults: `uLens=0.9`, `M_eff=0.45`, observer radius 24, critical impact (3\sqrt{3}M), finite-observer local tangent domain and matching flat reference angle.
- Radial disk material LUT generator, strict Python v1 readers, bounded Gaussian-coordinate quadrature references, directional source correction and ordered front-to-back transfer tests.
- GLSL helper coverage for LUT sampling, broken-ray approximation, annulus intervals, directional source and transmittance accumulation.
- These CPU/GPU helper results are limited by the test corpus and remain a stylized broken-ray approximation, not exact Schwarzschild geodesics or a global quadrature error bound.

### Native C++ CPU decoders

- `src/app/graphics/vulkan/lut_binary.h/.cpp`: strict little-endian v1 decoders and filesystem loaders for `GARG1DLT` (72-byte header + float32 payload) and `GARG1DMT` (88-byte header + RGBA32F payload).
- `tests/lut_binary_reader.cpp`: malformed and valid-file coverage; `tools/test_lut_binary_reader.sh` compiles with warnings-as-errors.
- The decoders validate the entire header and payload before publishing output; no Vulkan resource is allocated in the decoder.

### Native Vulkan 1D LUT images — target-device accepted

- `VulkanLutTextures` queries sampled/transfer-destination format support and 1D limits for `R32_SFLOAT` and `R32G32B32A32_SFLOAT`.
- It allocates device-local images, stages float32 payloads, flushes non-coherent staging memory, records `UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL`, waits an upload fence, then owns both image views and one nearest/clamp sampler.
- User ran this path on RX 5600 XT / RADV NAVI10 with Synchronization Validation. Both synthetic 16-texel textures uploaded; the 10-second clear-only frame loop presented 604 frames; 0 swapchain recreations; 0 validation errors; 0 warnings; the purple frame remained visible.
- This is target-GPU upload evidence. It does not yet verify shader sampling, file-based production assets or scene output.

### Scene Render descriptor ABI — added after the GPU upload test

Files:
- `scene_render_ubo.h` and `scene_render_ubo.glsl`: five 16-byte vec4 fields, 80-byte std140 ABI, C++ static assertions for alignment/size/offsets.
- `vulkan_scene_descriptors.h/.cpp`: set 0 binding 0 per-frame UBO; binding 1 deflection sampler1D; binding 2 disk material sampler1D.
- Two independent UBO buffers and descriptor sets map to two frames in flight. Update only after the matching frame-slot fence signals; non-coherent mapped UBO memory is flushed.
- `scene_render_descriptor_probe.vert/.frag` compile fixture keeps UBO/sampler binding and the analytic helper include call graph under SPIR-V validation.
- The frame-loop smoke now uploads both LUTs, creates descriptor sets and updates finite UBO test values for both slots before presenting.

The descriptor implementation has not yet been confirmed by the user's target GPU. It has not yet been bound to a graphics pipeline, and no shader has sampled the images on-device. Descriptor sets/UBOs must be destroyed before LUT image views/sampler; any future pipeline layout must be destroyed before the descriptor-set layout.

### CI evidence and new checks

- Actions run #45 passed parser tests, uploader compile, linked frame-loop harness, Python, shader/SPIR-V, Xlib and Vulkan smoke compile checks.
- Actions run #50 passed documentation follow-up.
- Actions run #54 passed migration/branch documentation.
- New descriptor code and the matching GLSL probe add compile/link and SPIR-V checks in the current workflow. Check the latest PR head's run before marking these new checks as passed.
- CI still does not build the complete `linux-wallpaperengine` application target.

### Next engineering steps

1. Confirm current Actions for descriptor C++ compile, frame-loop link and the Scene Render descriptor GLSL probe.
2. Run the updated frame-loop smoke once on RX 5600 XT with Synchronization Validation. Require both LUT upload lines, the new descriptor creation line, 0 validation errors/warnings and clean shutdown.
3. Add a diagnostic graphics pipeline that binds set 0 and actually samples both 1D LUTs. Keep it a diagnostic probe, not the final scene renderer.
4. Implement the production analytic Scene Render pass to per-frame linear HDR `RGBA16F` targets and a separate Post pass to the swapchain.
5. Connect analytic ray construction, annulus intervals, Gaussian-coordinate disk integration and front-to-back transfer. Preserve a single transmittance value over both broken-ray legs.
6. Only later integrate these owners into the existing application lifecycle and remove Sokol/Slang/audio/unneeded upstream features. Do not re-enable the old volumetric raymarch for disk thickness.

