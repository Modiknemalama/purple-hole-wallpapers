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

## Agent collaboration workflow

The detailed collaboration policy is in [`docs/AGENT_WORKFLOW.md`](AGENT_WORKFLOW.md). In brief: use the connected GitHub repository as the primary source for code/documentation analysis; request local commands only for target-machine checks or genuinely unpushed local state; keep commands and outputs small; and report remote and local Git state separately.

Remote branch check performed while preparing this documentation update (2026-11-29): GitHub exposed `main` and `work/analytic-lensing-disk-prototype`; the user's `integration/upstream-azpepoze-dbc43d6` branch was not present remotely. Do not assume the local integration merge or its later local edits are published. The policy update is isolated on `docs/github-first-agent-workflow-prototype` until reviewed/merged.

## Pending review branches and current next task (2026-11-30, refreshed after LUT reader work)

- Draft documentation PR: [#3 — GitHub-first agent workflow](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/3), from `docs/github-first-agent-workflow-prototype` into `work/analytic-lensing-disk-prototype`. It updates `AGENTS.md`, this handoff, the project-workflow skill and adds `docs/AGENT_WORKFLOW.md`.
- Draft code/audit PR: [#2 — analytic disk material and lensing math](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/2), from `work/analytic-lensing-coordinate-fix` into `work/analytic-lensing-disk-prototype`. It corrects the scene-compatible LUT mass/flat reference, adds tested binary serializers, fixes signed Gaussian-column integration, and adds coordinate/integration audits. Its CPU reference exposes ordered Gaussian-coordinate quadrature nodes/weights, tests smooth-core ray columns, both signs of `d_y`, synthetic two-leg transfer with one transmittance, directional beaming/tint correction and invalid-input guards. It adds `tools/generate_disk_material_lut.py`, strict version-1 readers in `tools/lut_binary.py`, malformed-file tests, the byte-level contract in `docs/LUT_BINARY_FORMATS.md`, and GLSL directional-source/front-to-back helpers. A Vulkan 1.2 fixture compiles the shared include and validates its SPIR-V in CI. The full next-chat instructions are in [docs/NEXT_CHAT_PROMPT.md](https://github.com/Modiknemalama/purple-hole-wallpapers/blob/work/analytic-lensing-coordinate-fix/docs/NEXT_CHAT_PROMPT.md).
- The earlier Gaussian-only PR #4 was closed without merging after its two-file change was consolidated into PR #2. The earlier workflow PR #1, based on the stale `main`, was also closed without merging. Do not merge either closed PR.
- PR #2 and #3 are open draft reviews, not merged. PR #2 head after the latest audit and prompt update is `717605ec1279aaa092112dd419061bbfb991c0da`; the latest code/test verification is GitHub Actions run [#34](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46460343283), triggered by commit `da58599808fad23c9291ae4b60f3e7ff6d8d650f`. Run #34 passed 46 Python tests in 17.917 s, then compiled `tools/tests/shaders/analytic_disk_include_test.frag` with `glslangValidator -V --target-env vulkan1.2` and validated the SPIR-V with `spirv-val --target-env vulkan1.2`. Commits after that tested source revision added documentation only. PR #3 remains on `docs/github-first-agent-workflow-prototype`; its head changes when this handoff is edited, so re-check GitHub rather than relying on a hash copied into this file. Re-check branch heads and CI before further edits.

### What remains unverified

- The checked-in CPU suite currently passes 46 tests in GitHub Actions. It includes the real material CLI writer/reader path and strict malformed-file tests for both GARG1DLT and GARG1DMT version-1 formats. The user's local workstation has not run that suite in this conversation; CI is the confirmed CPU test environment. Independent numerical reproductions are supplementary, not hardware/runtime validation.
- The shared `analytic_disk.glsl` include and its public helpers compile in a Vulkan 1.2 wrapper fixture and pass `spirv-val` in GitHub Actions. The actual native Scene Render shader, descriptor/image bindings, C++ LUT loader, Vulkan upload and GPU execution are not yet integrated or validated.
- No screenshot A/B, GPU timing or RX 5600 XT runtime validation has been performed for the analytic path.
- The user's local `integration/upstream-azpepoze-dbc43d6` branch and its uncommitted edits are still not published to GitHub. Preserve them; do not reset, rebase or overwrite them.
- From the latest user-provided local status, uncommitted edits include `docs/ANALYTIC_LENSING_DISK.md`, `scene/shaders/singularity/analytic_disk.glsl`, and `tools/tests/test_analytic_disk_math.py`. PR #2 intentionally leaves `ANALYTIC_LENSING_DISK.md` unchanged but also modifies the GLSL helper and analytic-disk tests. Reconcile those two overlapping files by diff before merging/cherry-picking; do not blindly overwrite the local versions.

### Next source-level task

Continue on GitHub without requesting broad local dumps. The current preferred smooth-core candidate in PR #2 uses a Gaussian-normalized vertical coordinate and exposes an ordered `(t, weight, position, radius)` node list. Its Python regression suite passed in GitHub Actions as recorded above. Its updated CPU corpus has 21 non-negligible camera-like rays with maximum relative column error about 0.229% and at most 45 observed nodes; the corresponding repository tests passed in GitHub Actions, but this finite corpus is not a proof of a global worst-case cost/error bound. The same quadrature does not resolve high-frequency `pnoise`/`pfbm` (representative error about 2.46%), so keep those as separate thin overlays or redesign them as band-limited detail.

The first offline radial material-profile generator is now in PR #2. It averages the base `diskSample()` contribution over angle and phase, converts mean plane alpha and base RGB into `{K(r),S0(r)}`, and writes a versioned RGBA-float32 LUT. Tests cover deterministic generation, normal-incidence alpha/radiance reconstruction, float32 finiteness at the dark outer edge, radial interpolation, the real CLI writer, binary-header decoding and strict rejection of invalid files. Directional beaming/tint correction has explicit CPU regression tests for negative, zero and positive `toward`, including input/tint guards. The format and Vulkan upload requirements are documented in `docs/LUT_BINARY_FORMATS.md`. No generated asset is committed or loaded by the scene, and full default 128×128×64 generation has not yet been benchmarked or visually compared against deterministic legacy-shader screenshots.

Then use the shared ordered quadrature nodes for `delta_tau` and source radiance; reverse transformed-node order for `d_y<0`; carry one transmittance across all intervals and both bent-ray legs. Keep cyan swirl highlights, arcs, holographic sweep, glitch chroma and meteors as separate overlays. The material LUT and vertical normal-incidence calibration are still source-level candidates, not an accepted visual replacement.

The shared GLSL include now has a CI-compiled Vulkan 1.2 wrapper fixture; this is not yet the actual renderer stage. The next native task is to implement the C++20 reader in the real renderer source tree using `docs/LUT_BINARY_FORMATS.md`, then connect deflection/material LUT images, descriptors, upload and lifetime before adding the actual Scene Render entry point. The current public prototype branch does not contain the user's unpublished C++ integration source; do not write a disconnected replacement application. Keep shader compilation/validation in CI. Do not request RX 5600 XT testing until the native Scene Render actually builds, launches and samples both LUTs.


### Copy-ready prompt for the next chat

The complete self-contained continuation prompt is maintained in [docs/NEXT_CHAT_PROMPT.md](https://github.com/Modiknemalama/purple-hole-wallpapers/blob/work/analytic-lensing-coordinate-fix/docs/NEXT_CHAT_PROMPT.md). It records architecture decisions, current branch/test state, strict LUT binary formats, safe Git rules, the C++/Vulkan integration order and the exact gate before local RX 5600 XT tests.
