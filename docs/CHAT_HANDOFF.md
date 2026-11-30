# CHAT HANDOFF — Purple Hole Wallpapers

## Current verified checkpoint — 2026-11-30

- Integration branch: `integration/upstream-azpepoze-dbc43d6`.
- Latest remote integration HEAD: `ba0790c77edd0796e626ca49e89e2ed64271cb23` (`Fix Xlib smoke test script temp path expansion`). The bounded smoke harness was added in `b554d298db9cc06d5a24ff8754b20bd88860340d`. The user's last confirmed local HEAD is `25b897091fbb0b6ec088069b4a7f9026baa7888d`; pull the two newer commits before local verification.
- Source import ancestry remains intact: import merge `b2cc18fec415a054c7aced032fa503cf2ba583a8`, with pinned upstream parent `dbc43d6447609a8845817fe0d5fb5bc473bee625`.
- New native platform files:
  - `src/app/platform/x11_platform/xlib_platform.h/.cpp`: RAII ownership of one `Display*` and one desktop `Window`; exact explicit output selection; primary-output default and first-active fallback only if the server reports no primary; EWMH desktop type/states set before mapping; WM_DELETE_WINDOW; resize, motion, enter/leave and button event translation; RandR monitor-change handling; root pointer coordinates; Display/Window accessors for the future Vulkan context.
  - `tests/xlib_platform_test.cpp`: display-independent output-selection tests.
  - `tests/xlib_window_smoke.cpp`: opt-in live X11 smoke harness; it verifies mapped state, monitor-sized geometry and EWMH properties, logs events/pointer coordinates, then closes after a mandatory 1–30 second timeout.
  - `tools/test_xlib_platform.sh`: compiles the unit tests and smoke harness with the system C++ compiler, `-lX11` and `-lXrandr`; no legacy xmake package resolution. The live window is not opened by default.
- The first attempt to build this test as an xmake target triggered the old project's global Sokol/QuickJS/miniaudio dependencies before compilation. That target was removed; the standalone script is now the supported test path.
- Verified CI [run #5](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46488198952) passed the original native Xlib compile/unit suite (**14 checks, 0 failures**), cppcheck, 12 Python reference tests and analytic GLSL → SPIR-V / Vulkan 1.2 validation.
- The first smoke-harness workflow attempt, [run #8](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46491280087), stopped before compilation because the script passed a literally escaped TMPDIR expression to `mktemp`. This was fixed in `ba0790c`.
- Latest [CI run #9](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46491625297) passed: cppcheck, all 12 Python tests, analytic GLSL/SPIR-V validation, compilation of both Xlib test executables, and execution of the 14 unit checks. CI only compiles the live-window harness; it does not open an X11 window.
- User-confirmed local checks on Linux Mint 22.3: `xmake validate-shaders` passed, Python tests passed 12/12, Vulkan reports AMD Radeon RX 5600 XT (RADV NAVI10) and `VK_KHR_xlib_surface`.
- Legacy `linux-wallpaperengine` baseline build remains blocked by missing shader-Slang SDK header `slang-com-ptr.h`; legacy X11 plugin target `x11` did build. Do not install Slang for the final architecture.
- `.gitignore` now ignores `__pycache__/` and `*.py[cod]`.
- User-confirmed local check at parent commit `25b8970` (before the smoke harness was added): `bash tools/test_xlib_platform.sh` compiled the original Xlib module/unit-test executable and passed **14 checks, 0 failures** with a clean Git status. The new script version and smoke executable still need to be compiled locally after pulling `ba0790c`.
- **Not yet verified:** actual Cinnamon EWMH stacking, live RandR hotplug behavior and WM close handling; no `VkSurfaceKHR`, Vulkan device, swapchain, native Scene Render/Post, GPU validation-layer run, screenshot or performance benchmark exists yet.

Next local checks, in the user's Cinnamon X11 session:
1. `git pull --ff-only` then `bash tools/test_xlib_platform.sh` — compile both executables and run the 14 display-independent checks.
2. `bash tools/test_xlib_platform.sh --window-smoke --seconds 5` — opt-in live test on the primary output. **This displays a temporary black desktop window over that output for up to five seconds**, then closes automatically. Do not run it while unsaved visual work or a presentation is on screen.

The live test checks map state, geometry and EWMH property presence, and logs pointer/window events. It does not by itself prove correct visual stacking or full hotplug behavior. Read this file first in a new chat, then re-check the live GitHub repository and the user's local branch before making changes.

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
