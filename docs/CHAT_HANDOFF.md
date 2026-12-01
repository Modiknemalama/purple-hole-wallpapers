# CHAT HANDOFF — Purple Hole Wallpapers

## Current checkpoint — 2026-12-01

### Remote review state

- Active development PR: [#5 — add analytic LUT data and native Vulkan upload](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/5).
- Base: `integration/upstream-azpepoze-dbc43d6`, original base checkpoint `8d1e70afa945bb88433710129db0fe86a874303d`.
- Head branch: `work/native-lut-binary-loader`. PR #5 is still Draft and not merged; the integration branch has not been modified by this work.
- The branch selectively ports compatible analytic lensing/disk improvements from divergent PR #2. Do not merge PR #2 wholesale.
- The target workstation's local branch/HEAD must still be checked before any further local build or source edit. The latest user-provided live test proves the uploader version was pulled and executed, but not that all later descriptor commits are on that clone.

### Target machine and confirmed GPU test

- Linux Mint 22.3 Cinnamon/X11, output HDMI-A-0, 1920×1080.
- AMD Radeon RX 5600 XT (RADV NAVI10), Mesa 25.2.8.
- Vulkan loader/headers 1.3.275; device API 1.4.318.
- `VK_LAYER_KHRONOS_validation` is available. Synchronization Validation is enabled with `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`.

**LUT upload acceptance passed on the target GPU.** User confirmed the dark-purple frame remained visible and supplied this live test output:

| Measurement | Result |
|---|---:|
| Runtime | 10 seconds |
| Deflection image | `R32_SFLOAT`, 16 texels, uploaded |
| Material image | `R32G32B32A32_SFLOAT`, 16 texels, uploaded |
| Presented frames | 604 |
| Swapchain extent | 1920×1080 |
| Swapchain recreations | 0 |
| Validation errors | 0 |
| Validation warnings | 0 |

The log confirmed `VK_EXT_swapchain_maintenance1 present fences enabled` and `VK_LAYER_KHRONOS_validation enabled`. This verifies format support, image/view/sampler creation, staging upload, transfer-to-shader-read layout transition, destruction, and steady-state present under Synchronization Validation. The smoke used synthetic in-memory 16-texel arrays and a clear-only presenter. It did **not** load the generated LUT files, bind a descriptor set, execute a shader that samples them, render the analytic scene, or test resize while present fences are enabled.

### Implementation on work/native-lut-binary-loader

CPU and upload path:
- `src/app/graphics/vulkan/lut_binary.h/.cpp`: strict little-endian v1 decoders and filesystem readers for `GARG1DLT` (72-byte header + float32 samples) and `GARG1DMT` (88-byte header + RGBA32F samples).
- `src/app/graphics/vulkan/vulkan_lut_textures.h/.cpp`: validates physical-device format/extent support, allocates device-local 1D images, stages payloads, transitions to `SHADER_READ_ONLY_OPTIMAL`, and owns image views plus a shared nearest/clamp sampler.
- Target upload smoke passed as recorded above.

New Scene Render descriptor contract (added after the successful target upload test; not yet run on the target GPU):
- `scene_render_ubo.h` and `scene_render_ubo.glsl`: five 16-byte `vec4` fields, fixed 80-byte std140 ABI with C++ `static_assert` offsets.
- `vulkan_scene_descriptors.h/.cpp`: descriptor set 0 binding 0 per-frame UBO; binding 1 deflection `sampler1D`; binding 2 disk material `sampler1D`.
- Two descriptor sets and two separate persistently mapped UBO buffers match the presenter's two frame slots. Update a slot only after its frame fence is signaled. Non-coherent UBO memory is explicitly flushed.
- `scene_render_descriptor_probe.vert/.frag`: shader contract fixture exercises the UBO layout and analytic LUT helper call graph. It is a compile probe, not the production Scene Render shader.
- `tests/vulkan_frame_loop_smoke.cpp` now creates both LUT resources, creates descriptor sets, writes finite test UBO values for both slots, then runs the clear-only presenter. Its updated compile/link and descriptor creation still need CI and target-device verification.

### CI evidence

- GitHub Actions run [#45](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46635338855) passed the CPU readers, uploader compile, linked frame-loop harness, Python, GLSL/SPIR-V, Xlib and Vulkan smoke compile checks.
- Run [#50](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46635804112) passed the documentation follow-up.
- Run [#54](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46636381119) passed the updated project/migration documentation.
- The newest descriptor-owner commits add C++ compile/link and a shader fixture to CI; check the current PR head and Actions run before reporting those new checks as passed.
- CI does not build the complete `linux-wallpaperengine` application target.

### Next actions

1. Confirm CI for the descriptor owner, two-frame UBOs, and Scene Render descriptor shader probe.
2. Run the updated frame-loop smoke once on the target GPU with Synchronization Validation. Expect both 1D upload log lines plus a new line confirming two Scene Render descriptor sets/UBO slots; require zero validation errors and warnings.
3. Add a diagnostic graphics pipeline that binds these sets and actually samples both LUTs. Keep it explicitly a probe; it must not replace the two-pass target architecture.
4. Implement the production analytic Scene Render pass to per-frame linear HDR `RGBA16F` images, then a separate Post pass to the swapchain. Keep transmittance continuous across both broken-ray legs; do not re-enable the old volume raymarch for disk thickness.
5. Integrate the native context/platform/resource owners into the existing application lifecycle only after their interfaces are stable; then remove Sokol/Slang/audio and unused universal runtime features in controlled stages.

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
