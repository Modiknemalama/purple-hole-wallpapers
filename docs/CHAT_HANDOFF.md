# CHAT HANDOFF — Purple Hole Wallpapers

## Current checkpoint — 2026-12-01

- Branch: `integration/upstream-azpepoze-dbc43d6`.
- Target workstation: Linux Mint 22.3 Cinnamon/X11, output HDMI-A-0, AMD Radeon RX 5600 XT (RADV NAVI10), Mesa 25.2.8; application requests Vulkan 1.2.
- The Vulkan/Xlib continuous frame-loop harness is compiled and has been run on the target GPU. It is still a clear-only smoke harness, not the finished GARGANTUA-Δ9 renderer.
- User installed `vulkan-validationlayers` 1.3.275.0. Synchronization Validation was enabled with `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`; the harness confirmed `VK_LAYER_KHRONOS_validation enabled`.
- The original acquire/layout hazard was fixed by commit `a0f9382308b97dc0d093ddb6a4801e4b6f468de2` (external render-pass dependency stage aligned with acquire wait stage). Commit `fa344a283b779132826b3b0188f4a941a4061946` added validation counters and makes the harness fail on validation errors.

### Resize/recreation — successful before present fences were added

These are completed tests and must not be described as pending or requested again:

- Visual 60-second resize test: 1920×1080 → 1680×1050 → 1920×1080; 3587 presented frames, 2 swapchain recreations, 2 X11 resize events, 2 RandR geometry events, final 1920×1080. The user confirmed the dark-purple frame remained visible during the test.
- Separate 60-second resize test with Synchronization Validation enabled on the pre-present-fence path: 3583 presented frames, 2 swapchain recreations, 1 X11 resize event, 2 RandR geometry events, final 1920×1080, 0 validation errors and 0 warnings. The first recreation followed the changed X11 extent; the return to 1920×1080 was triggered by acquire/present returning `SUBOPTIMAL`, not by a second logged ConfigureNotify.
- These results prove the prior image-reacquire-based presenter handled real resize/recreation and returned to the original extent. They do not exercise the later `VK_EXT_swapchain_maintenance1` present-fence branch.

### Present-fence path — successful static-extent tests

The target GPU advertises instance `VK_EXT_surface_maintenance1`, device `VK_EXT_swapchain_maintenance1`, and `swapchainMaintenance1 = true`. The user’s live harness explicitly printed `VK_EXT_swapchain_maintenance1 present fences enabled`.

All three extension-enabled runs below completed with 0 validation errors and 0 warnings:

| Run | Presented frames | Duration | Swapchain recreations | Resize/RandR events |
|---|---:|---:|---:|---:|
| Static extent A | 1805 | 30 s | 0 | 0 / 0 |
| Static extent B | 3604 | 60 s | 0 | 0 / 0 |
| Static extent C | 3604 | 60 s | 0 | 0 / 0 |

The 60-second runs also completed the harness shutdown path without printed shutdown errors. Since no resize occurred, these runs verify steady-state present-fence use and normal shutdown, not present-fence retirement during swapchain replacement.

### Current implementation and exact remaining gap

- Direct Vulkan 1.2 Xlib presenter, two frame slots and one render-finished semaphore per swapchain image.
- `VK_EXT_surface_maintenance1` and its `VK_KHR_get_surface_capabilities2` dependency are enabled when available. The device queries/enables `VK_EXT_swapchain_maintenance1` and its feature.
- In the extension path, one present fence is associated with each swapchain image. The fence is waited before that image’s render-finished semaphore is reused; pending present fences are waited before old swapchain-dependent resources are destroyed and during presenter shutdown. `vkDeviceWaitIdle` is used for graphics work, not as a substitute for present fences.
- If the extension/feature is unavailable, the presenter reports that and retains the Vulkan 1.2 image-reacquire fallback.
- **Not yet verified:** an actual resize/recreation while the extension-enabled present-fence path is active. This is the one remaining combined-path check; it is distinct from, and does not invalidate, the already-passed resize tests above. Do not repeat the old fallback resize test as though it had not been completed.
- Present-fence signal permits safe reuse/destruction of associated presentation resources and wait-semaphore payloads; it does not necessarily mean physical scanout has completed.

### Next local actions

1. Pull the latest integration branch and run the compile-only harness once to pick up the newline diagnostic fix and current documentation:
   ```bash
   cd ~/src/purple-hole-wallpapers
   git pull --ff-only
   bash tools/test_vulkan_frame_loop.sh
   ```
2. Do not repeat the already-passed pre-present-fence resize test or the already-passed static-extent tests. If the present-fence retirement path is to receive a separate target-device acceptance test, run one 60-second SyncVal session with the extension-enabled path and change 1920×1080 → 1680×1050 → 1920×1080 during that same run. Require 2 swapchain recreations, final 1920×1080, and 0 validation errors/warnings.
3. After the retirement path is accepted (or explicitly waived with the limitation recorded), proceed to per-frame RGBA16F Scene Render targets and the separate Post pass. Keep the approved analytic-lensing/disk route; do not restore runtime raymarching for disk thickness.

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


## New development checkpoint — 2026-12-01 — Native CPU LUT reader

The active GitHub integration branch was verified at 8d1e70afa945bb88433710129db0fe86a874303d. A dedicated branch work/native-lut-binary-loader was created from that exact integration HEAD. Do not assume the user's local checkout is at either revision; inspect its branch/status before local commands.

### Selective analytic prototype port

PR #2 could not be merged as a whole: its source branch diverged from integration (99 commits ahead and 794 behind). The relevant files are being ported selectively. The feature branch includes the corrected deflection LUT normalization for scene uLens=0.9 (M_eff=0.45), finite-observer local-angle flat reference, local tangent impact domain, radial material LUT generator, strict Python readers, expanded quadrature/transfer tests, and a fuller GLSL include test fixture.

### Native C++ CPU decoder

Added on work/native-lut-binary-loader:
- src/app/graphics/vulkan/lut_binary.h/.cpp — explicit little-endian v1 decoders and file readers for GARG1DLT (72-byte header + float32 payload) and GARG1DMT (88-byte header + RGBA32F payload).
- tests/lut_binary_reader.cpp — valid inputs and invalid magic/version/count, malformed size, invalid physical/material domains, NaN/Inf and negative payloads.
- tools/test_lut_binary_reader.sh — C++20 test runner with warnings promoted to errors.

Both decoders validate the full input before publishing the decoded output, and do not call Vulkan. The source file is picked up by the current xmake src/**.cpp source glob. This still does not prove the full application target compiles. The reader is not wired into application startup, and there are no committed binary LUT assets or production descriptors.

### CI added on the feature branch

The workflow now has a native C++ LUT reader test, a standalone Vulkan LUT uploader compile test, a Vulkan 1.2 analytic helper fixture compile/SPIR-V step, and all existing Xlib/Vulkan smoke compile checks. The new reader/uploader/fixture/compile suite passed in Actions run #45 for the earlier stage-2 source head. The latest documentation-only commits will trigger a fresh run; do not infer target-GPU execution from this CI result.

### Next engineering steps

1. Resolve any CI/compiler findings from the native parser tests; add malformed-file cases as needed.
2. Review native Vulkan physical-device support for 1D optimal-tiled sampled + transfer-destination images in R32_SFLOAT and R32G32B32A32_SFLOAT.
3. Implement staging uploads, image/view/sampler ownership and in-flight lifetime handling for both LUTs; retain float32 first.
4. Define the actual production Scene Render UBO/descriptor contract and fragment shader entry point, then connect the helper functions.
5. Add per-frame linear HDR RGBA16F Scene Render targets and keep Post as a separate pass.
6. Only after a complete app build and target-GPU shader execution, request scene screenshots/A-B and per-pass GPU timestamps.

Do not re-import upstream or merge PR #2 blindly. Do not repeat the already-passed static presenter tests. Keep old disk volume raymarch disabled and preserve the no-audio constraint.


## Native Vulkan LUT image upload — 2026-12-01

The feature branch now adds:
- src/app/graphics/vulkan/vulkan_lut_textures.h/.cpp — owns two immutable 1D optimal-tiled images, image views and one nearest/clamp sampler.
- It checks maxImageDimension1D, format feature bits and vkGetPhysicalDeviceImageFormatProperties for VK_FORMAT_R32_SFLOAT and VK_FORMAT_R32G32B32A32_SFLOAT with TRANSFER_DST | SAMPLED usage before creating either image.
- It uploads the decoder's float32 arrays via host-visible staging buffers, flushes non-coherent mapped memory when necessary, submits one graphics command buffer, transitions UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL, and waits for an upload fence before releasing staging resources.
- tests/vulkan_frame_loop_smoke.cpp now creates small synthetic 16-texel LUTs and calls VulkanLutTextures::initialize before the clear-only presenter; tools/test_vulkan_frame_loop.sh links the new source. This provides a target-device upload smoke when explicitly run, but does not sample the images in a shader.
- tools/test_vulkan_lut_textures.sh compiles the uploader alone with C++20 and warnings-as-errors.

CI run [#45](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46635338855) passed every step, including the uploader compile test and the linked frame-loop harness compile. This proves compiler/link compatibility on the CI runner only; no physical GPU or validation-layer upload execution has yet been reported. The actual generated asset files are not loaded by the current smoke; it uses synthetic data to exercise the two image formats, staging, transitions and destruction.

Resource lifetime rule: destroy VulkanLutTextures before VulkanContext/device shutdown. This owner is not yet attached to the main application's lifecycle, no descriptor sets reference the images, and there is no production Scene Render shader sampling them.

### One target-device gate

After pulling the current feature branch, run once on the user's Linux Mint/X11 RX 5600 XT with Synchronization Validation enabled:

```bash
cd ~/src/purple-hole-wallpapers
git status --short --branch
git fetch origin
git switch work/native-lut-binary-loader
git pull --ff-only
VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT bash tools/test_vulkan_frame_loop.sh --seconds 10 --output HDMI-A-0
```

This test creates a temporary desktop window over HDMI-A-0 for 10 seconds, uploads both synthetic 1D LUT images, then runs the existing clear-only present loop. Require both LUT upload log lines, zero validation errors and warnings, and clean shutdown. Do not repeat the earlier static/resize presenter tests as generic tests; this one has the new upload path.
