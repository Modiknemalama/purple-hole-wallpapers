# CHAT HANDOFF — Purple Hole Wallpapers

Read this file first in a new chat, then re-check the live GitHub repository and the user's local branch before making changes.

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
- Local merge commit has NOT been pushed. Do not claim it exists on GitHub until branch/commit is fetched remotely.
- Public remote `main` was checked on 2026-11-29 at `1051921bcd5eba3c98f37eebea020ad4b6ee693d`. It contains docs and scene assets, but no imported upstream `src/`, `xmake.lua` or full `third_party/` tree. Re-check the live branch before work.
- Last observed local status had three accidental untracked files (`-files -u`, `e --verify MERGE_HEAD`, `tatus --short --branch`). The user was instructed to remove only these files, but no post-removal status was supplied. Verify before further local edits.
- Do not push the local integration branch without explicit approval.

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

 
## Remote verification checkpoint — 2026-11-30

This checkpoint supersedes older statements about the latest remote branch/CI observation.

- Live GitHub currently exposes six branches: `main`, `work/analytic-lensing-disk-prototype`, `work/analytic-lensing-coordinate-fix`, `fix/analytic-disk-gaussian-direction`, `docs/github-first-agent-workflow`, and `docs/github-first-agent-workflow-prototype`.
- Recursive trees were checked at the live HEAD of all six branches. None contains C/C++ source files (`.c/.cc/.cpp/.cxx/.h/.hh/.hpp/.hxx`) or a project build entry point (`xmake.lua`, `CMakeLists.txt`, or `Makefile`). The analytic branch contains the Python reference/generators, binary readers/tests, scene assets, GLSL helper and include fixture only.
- No remote branch named `integration/upstream-azpepoze-dbc43d6` exists. The previously documented import merge `b2cc18fec415a054c7aced032fa503cf2ba583a8` remains a user-reported local-only commit; it was not fetched or independently verified in this session.
- At inspection time, PR #2 remained open/draft from `work/analytic-lensing-coordinate-fix` into `work/analytic-lensing-disk-prototype`. PR #3 remained open/draft; a follow-up live metadata read reports mergeable=true. PR #4 was closed without merge. No PR was merged.
- Latest observed PR #2 Actions run was [#42](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46464614242), on head `717605ec1279aaa092112dd419061bbfb991c0da`. Its `unit-tests` job passed: 46 Python tests in 13.158 s, Vulkan 1.2 compilation of `tools/tests/shaders/analytic_disk_include_test.frag`, and `spirv-val --target-env vulkan1.2` validation. This is still only a helper-include fixture, not a native Scene Render compile or GPU test.
- No C++ loader, Vulkan LUT image upload, descriptor wiring, native Scene Render entry point, application build, GPU run, screenshot A/B or timing was performed.

### Immediate next gate

Do not create a replacement renderer or guess the local C++ module layout. Resume native integration only after the user publishes or provides the existing `integration/upstream-azpepoze-dbc43d6` source tree. Then inspect its actual build target, renderer/resource ownership and shader pipeline, compare its ancestry/tree against the pinned upstream and target history, and resolve the integration diff before editing. Keep the old disk volume raymarch disabled.


## 16. Critical correction: local C++ source exists (2026-11-30)

The previous remote-only check was valid only for the six published remote branches. It did **not** establish that the user's project lacks C++ source. The user explicitly clarified that ~/src/purple-hole-wallpapers already contains the imported AzPepoze C++20/xmake tree (497 imported files) on integration/upstream-azpepoze-dbc43d6; the last known subsequent local merge is 58efff8 (Merge analytic lensing and disk thickness prototype). Do not import upstream again, create a demo runtime, or describe the project itself as source-blocked.

This session cannot read that local-only ref yet. The pinned upstream commit dbc43d6447609a8845817fe0d5fb5bc473bee625 was independently inspected and confirms the real source layout. See docs/NATIVE_RUNTIME_SOURCE_MAP.md for exact upstream file paths and the Sokol/Slang versus Vulkan boundary. Those findings are a source map, not proof that the local merged files are byte-identical; inspect exact local HEAD and user edits when access is provided.

The remaining blocker is only **source access for this session**. The next valid step is a normal non-force push of the existing integration branch as a new remote ref, or transfer of a git bundle containing the exact committed revision. Do not push on the user's behalf, force, or include uncommitted files by surprise. The separate ~/src/linux-wallpaperengine checkout is not an authoritative substitute.


## 18. Native backend migration boundary — 2026-11-30

The user clarified that the target is to preserve useful application, scene and CPU asset infrastructure while replacing the Sokol/Slang graphics path with a purpose-built Vulkan 1.2 backend. The upstream Vulkan GPU enumerator is not a renderer: it enumerates physical devices but creates no target VkDevice/queues/surface/swapchain/command buffers/pipelines. The X11 plugin works on a Sokol-created window; it is not the native Xlib window owner. Sokol types leak into EngineContext, Scene2DRuntime, image layers and AssetManager GPU upload. Slang compiles shader sources at runtime and is linked by xmake; target GLSL 450 must be compiled at build time.

Preserve CLI/app policy, CPU update/time/input, scene math/camera/animation, pure parsing and only the CPU asset decode required by the fixed scene. Replace Sokol window/frame/presentation and graphics resources with Xlib + direct Vulkan. Split CPU decode from Vulkan upload. Do not port the generic 2D layer/effect renderer wholesale. The detailed file-by-file dependency and ownership map is docs/NATIVE_BACKEND_MIGRATION_MAP.md; it supersedes broad assumptions in older source-map notes.


## Latest live verification — 2026-11-30 (Actions #51)

This checkpoint supersedes the older run-#42 observation above.

- PR #2 remains open and draft: https://github.com/Modiknemalama/purple-hole-wallpapers/pull/2
- At the start of this checkpoint its head was `af9e4223ed091aa1a09143fa2414de84cab57e30` on `work/analytic-lensing-coordinate-fix`.
- GitHub Actions run [#51](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46469689085) for that exact head succeeded: 46 Python tests, Vulkan 1.2 compilation of `tools/tests/shaders/analytic_disk_include_test.frag`, and `spirv-val --target-env vulkan1.2`.
- Run #51 validates the Python reference/generators/readers and the helper-include fixture only. It does not compile the imported C++ application, compile a real Scene Render entry point, upload the LUTs, or execute on a GPU.
- PR #3 remains open and draft: https://github.com/Modiknemalama/purple-hole-wallpapers/pull/3, head `66547c0380949f8df8e6094c9336998f9a1eb67f`.
- The six published branches remain `main`, `work/analytic-lensing-disk-prototype`, `work/analytic-lensing-coordinate-fix`, `fix/analytic-disk-gaussian-direction`, `docs/github-first-agent-workflow`, and `docs/github-first-agent-workflow-prototype`. The user's existing local `integration/upstream-azpepoze-dbc43d6` is still not published; this is a source-access limitation for this session, not absence of the local C++ project.
- No PR was merged. Do not merge either draft until overlap with the user's local integration tree has been inspected.

**Next action:** obtain safe read access to the exact committed local integration tree (normal non-force branch push or git bundle), then inspect full HEAD, ancestry, status and diff before C++ edits. Do not create a replacement renderer, re-import upstream, or request RX 5600 XT testing before the actual application builds and samples both LUTs.


## Latest LUT generator hardening — 2026-11-30

- `tools/generate_disk_material_lut.py` now rejects non-finite scalar material parameters before profile sampling or file creation.
- New tests cover NaN/Inf across seed, color mix, radius, scale height and alpha parameters; the CLI regression confirms `--color-mix nan` fails without writing an output file.
- Actions run [#55](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46471927967) passed 48 Python tests in 11.046 s, the Vulkan 1.2 helper include compile and SPIR-V validation. Tested code/test revision: `f71f1f4931950595f770947cd213caa4fa60b1ca4`; the later `9f4d1f30bd310d96d51be985f7156a795b619f08` commit is whitespace-only.
- PR #2 remains open/draft and unmerged. Its current head before this handoff refresh is `9f4d1f30bd310d96d51be985f7156a795b619f08`.
- None of this advances native integration: the C++20 LUT reader, Vulkan upload/descriptors, real Scene Render entry point and GPU validation remain pending until the existing local integration source tree is made accessible.
