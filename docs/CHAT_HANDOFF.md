# CHAT HANDOFF — Purple Hole Wallpapers

## Current checkpoint — 2026-12-01

- Branch: `integration/upstream-azpepoze-dbc43d6`.
- User pulled documentation checkpoint `b005a7b21e07a1486911a707418c0cb5329c03dd`.
- Real display-mode change was tested on Linux Mint 22.3 Cinnamon/X11, HDMI-A-0, AMD Radeon RX 5600 XT (RADV NAVI10): 1920×1080 → 1680×1050 → 1920×1080 during one 60-second run.
- Before the fix, the test finished with 3593 accepted present operations, 20 swapchain recreations, 4 combined X11 resize/output events and final extent 1920×1080. The smoke harness returned passed, but the repeated recreations exposed a resize race; this is not accepted as a successful resize test.
- Root cause: RandR output geometry was copied into the platform's window width/height before asynchronous `XMoveResizeWindow()` had been confirmed by `ConfigureNotify`. The test also marked the swapchain dirty immediately on `OutputChanged`, while Vulkan surface `currentExtent` still reflected the previous window size.
- Source fix commit: `158e4f4d96d3fb5e8e3d6dacfeb4fce500d72263`. `XlibPlatform::width()/height()` now change only on actual `ConfigureNotify`; RandR updates output geometry and requests the window move/resize but does not directly trigger swapchain recreation.
- The smoke harness now counts `X11 window resize events` separately from `XRandR output geometry events`; only a real changed `ConfigureNotify` marks the swapchain dirty.
- Compile-only and live retest of the new source commit have not yet been run by the user. CI result for the new source commit must be checked before claiming it passed.
- A previous one-shot dark-purple frame was visually confirmed with Nemo Desktop running, but uninterrupted visibility throughout the full 30/60-second runs and during a resize has not been explicitly confirmed.
- `VK_LAYER_KHRONOS_validation` is not installed/enabled on the target workstation.

## Current implementation — continuous presenter

- `src/app/graphics/vulkan/vulkan_presenter.h/.cpp`: two frame slots, per-slot command buffers/acquire semaphores/fences, image-indexed present semaphores, image-in-flight fence map, swapchain recreation, zero-extent pause, bounded 100 ms acquire polling.
- XRandR output geometry and actual X11 client-window dimensions are now separate states. The latter is updated only by `ConfigureNotify`.
- RandR `OutputChanged` causes `XMoveResizeWindow()`; only the subsequent changed `ConfigureNotify` requests swapchain recreation.
- Smoke output reports window resize and output geometry event counts independently.
- No queue/device idle in the steady-state loop. Controlled recreation/shutdown still uses `vkDeviceWaitIdle`.
- Known lifetime limitation: `VK_EXT/KHR_swapchain_maintenance1` present fences are not enabled; device idle does not formally prove that every presentation-engine operation has completed. Resolve before production.

## Next local verification

Pull the source fix:

```bash
cd ~/src/purple-hole-wallpapers
git pull --ff-only
bash tools/test_vulkan_frame_loop.sh
```

Then run:

```bash
bash tools/test_vulkan_frame_loop.sh --seconds 60 --output HDMI-A-0
```

During the run, switch to the already confirmed supported mode and restore the original mode:

```bash
xrandr --output HDMI-A-0 --mode 1680x1050
xrandr --output HDMI-A-0 --mode 1920x1080 --rate 60
```

Wait a few seconds at 1680×1050 before restoring 1920×1080. Acceptance:
- exactly one actual window resize notification and one swapchain recreation for each size transition (normally two of each total);
- no repeated recreate loop while Vulkan surface `currentExtent` still has the old size;
- the recreated extents are 1680×1050 and then 1920×1080;
- test exits normally with final extent 1920×1080 and no Vulkan errors.

Report whether the purple frame remains visible while the display changes and for the rest of the run. Do not stop Nemo or change EWMH desktop hints.

Only after resize is clean, continue with Vulkan validation-layer/synchronization testing and a formal present-resource retirement strategy. Keep the renderer clear-only; do not add HDR targets or Scene Render/Post before synchronization and lifetime issues are resolved.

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
- No build of the imported merge or native Vulkan application has been reported.
- No GPU timings, FPS baseline, validation-layer run or image A/B test exists yet.
- Do not claim build/runtime/performance success without fresh user-provided evidence.

## Analytic lensing / disk prototype — current task

User clarification (2026-11-29): the old disk volume was deliberately disabled at uThick=0.01 to avoid artifacts. Do not re-enable the old volume branch and do not restore runtime raymarching for disk thickness. The approved target is analytic disk thickness integrated along a 1D-LUT-bent path.

Remote prototype branch: work/analytic-lensing-disk-prototype, created from public main 1051921bcd5eba3c98f37eebea020ad4b6ee693d. It is not merged into main and does not contain the imported engine source.

Added:
- docs/ANALYTIC_LENSING_DISK.md — algorithm, assumptions, limitations and integration order.
- tools/generate_deflection_lut.py — standard-library offline finite-observer Schwarzschild deflection table generator.
- tools/tests/test_generate_deflection_lut.py — numerical/header/interpolation tests.
- tools/tests/test_analytic_disk_math.py — annulus interval, Gaussian integral and optical-depth reference tests.
- scene/shaders/singularity/analytic_disk.glsl — impact parameter, broken-ray direction, analytic cylinder/annulus intervals, 1D LUT sampling, erf approximation, Gaussian column density and optical-depth helpers.
- Updated DEVELOPMENT_PLAN.md, KNOWLEDGE_BASE.md, REFERENCE_INDEX.md, UPSTREAM_FORK.md, AGENTS.md and Vulkan/shader skills to reflect the approved Scene Render path.

Prototype implementation commit: ff45e989aae3926b2c60c43317cefa038565dd01 (single squashed commit based on public main; this handoff update will be a follow-up commit).

Verification actually performed in the editing environment:
- python -m unittest -v tools/tests/test_generate_deflection_lut.py — 11 tests passed (5 LUT tests + 6 analytic disk math tests).
- Default LUT generation — 2048 entries, 8264-byte output (72-byte header + 8192-byte float32 payload), all values finite.
- Quadrature convergence spot checks at 512 vs 2048 Simpson intervals differed by less than 1e-7 radians for tested impact parameters; 1000-point hybrid-LUT interpolation sweep stayed below 0.001 rad maximum error.
- glslangValidator and spirv-val were not installed; analytic_disk.glsl has NOT been compiled or validated as SPIR-V.
- No Vulkan app integration, GPU run, screenshot A/B, or performance benchmark has been performed.

Algorithm boundary: the 1D LUT stores total deflection angle versus impact parameter for an observer radius near 24M. It does not store the full geodesic r(phi). The initial renderer will use a two-segment thin-lens/broken-ray approximation, analytic cylinder-annulus intersections and Gaussian column integration. If far-side lensing is inadequate, evaluate a 2D trajectory LUT; do not fall back to runtime raymarching for disk thickness.

## Next tasks

1. Re-check the user's local `~/src/purple-hole-wallpapers` status and HEAD; preserve any uncommitted changes and the known diagnostics in `~/src/linux-wallpaperengine`.
2. Fetch `work/analytic-lensing-disk-prototype` and integrate it into the local upstream-import branch only after confirming the common base and a clean, understood diff.
3. Compile the analytic helper through the actual Vulkan GLSL 450 Scene Render shader; install/use glslangValidator and spirv-val, then validate the UBO/descriptor contract.
4. Implement impact-parameter calculation and the two-segment thin-lens path; add exact analytic cylinder-annulus interval solving.
5. Connect generated LUT loading to the native Vulkan renderer, checking sampled-image format support and camera-radius tolerance.
6. Implement analytic disk source function, Gaussian column integration and front-to-back optical-depth compositing.
7. Preserve the old raymarch render as a reference and run fixed-time/camera A/B screenshots plus per-pass GPU timestamps on the RX 5600 XT.
8. Only after visual/performance acceptance, switch the target Scene Render path; keep post-processing separate.

## Workflow rules

- Read `AGENTS.md`, this file, `DEVELOPMENT_PLAN.md`, `DEPENDENCY_AUDIT.md` and the relevant skill before editing.
- Always re-check the live branch and fresh file SHA before GitHub edits.
- Keep source import, baseline build, Vulkan renderer, shader optimization and dependency removal as separate commits.
- Do not run destructive Git commands in `~/src/linux-wallpaperengine`; it contains user diagnostic changes.
- Never claim unperformed builds, captures, benchmarks or tests.
