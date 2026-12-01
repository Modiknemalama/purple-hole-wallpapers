# Upstream fork integration status

Status checked: 2026-12-01.

## Current repository and branch boundaries

The active development line is the published branch `integration/upstream-azpepoze-dbc43d6`. Its verified base checkpoint is `8d1e70afa945bb88433710129db0fe86a874303d`.

The default `main` branch remains an older documentation/scene-preparation line. It is not the active imported-source runtime branch. Do not infer the contents of integration from main.

The active integration branch contains:
- Pinned AzPepoze C++20/xmake source import (497 files).
- Transparent upstream history merge `b2cc18fec415a054c7aced032fa503cf2ba583a8`.
- Analytic lensing/disk prototype merge `58efff82d7360cab01fd3e86f5e2c1b7019f6707`.
- Native Xlib/XRandR and Vulkan context/presenter smoke scaffolding.

The separate review branch `work/native-lut-binary-loader` is based directly on integration. PR #5 is open and draft; it selectively ports analytic LUT/math changes and adds native CPU LUT readers plus a standalone Vulkan 1D image uploader. It is not merged into integration. The local workstation clone's branch, HEAD and dirty state are unknown until inspected on that machine.

## Upstream identity and source provenance

- Engine: [AzPepoze/linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine)
- Pinned upstream revision: `dbc43d6447609a8845817fe0d5fb5bc473bee625`
- Target repository: [Modiknemalama/purple-hole-wallpapers](https://github.com/Modiknemalama/purple-hole-wallpapers)
- Active integration branch: `integration/upstream-azpepoze-dbc43d6`
- Original import merge: `b2cc18fec415a054c7aced032fa503cf2ba583a8`
- Analytic prototype merge: `58efff82d7360cab01fd3e86f5e2c1b7019f6707`

The target repository was observed with GitHub `fork: false`; its imported source history is nevertheless joined through the explicit Git merge. Do not re-import upstream or rewrite history merely to obtain a GitHub fork relationship.

Do not confuse AzPepoze/linux-wallpaperengine with Almamu/linux-wallpaperengine, a different C++/CMake/OpenGL project. Do not assume that the separate local `~/src/linux-wallpaperengine` checkout is the target repository; it contains the user's own diagnostic changes.

## Main architecture boundary

The imported `linux-wallpaperengine` executable is still on the upstream Sokol App/GFX and runtime Slang path:
- `src/app/main.cpp` uses Sokol App callbacks and calls `sg_setup`.
- `src/app/frame_loop.cpp` uses Sokol pass/commit calls.
- Runtime shader preparation still uses Slang.
- Audio initialization remains in the generic application path unless explicitly disabled.

The direct Vulkan/Xlib components are separate testable helpers. The presenter retains a clear-only/default mode and also supports a diagnostic Scene→HDR→Post mode with fence-safe GPU timestamps. This diagnostic presenter is not wired into the main application renderer.

Target architecture remains:
- Xlib owns the desktop window and event loop; XRandR selects and tracks the output.
- One Vulkan 1.2 context owns instance, surface, physical/logical device and graphics/present queues.
- Two frames in flight with explicit swapchain synchronization.
- Scene Render writes linear HDR `RGBA16F` to a per-frame intermediate.
- Separate Post pass samples the matching frame slot and presents.
- GLSL 450 is compiled to SPIR-V at build time; no runtime Slang.
- No audio, no video, and no universal-engine features unless a retained scene callsite proves they are required.

The native Vulkan LUT image owner on PR #5 checks image-format support and creates two 1D sampled textures (`R32_SFLOAT`, `R32G32B32A32_SFLOAT`) from already-validated CPU arrays. The upload passed on the target RX 5600 XT under Synchronization Validation. The fixed two-frame Scene Render descriptor owner, HDR targets and separate Post descriptors have passed CI and are exercised through the target-GPU diagnostic Scene→HDR→Post path. None of these helpers are attached to the main application's startup.

## PR #1 scene/launcher reference

Gargantua-Delta9 PR #1 is an adaptation/scene reference, not a clean engine import bundle:
- It contains scene-specific patches against the pinned upstream revision.
- It tracks `scene.pkg` and `sounds/gargantua-ambient.wav`, and its SceneScript retains audio hooks (`lastSound`, `sound`, and audio-layer lookup).
- The target repository's scene source is kept audio-free. Do not copy the packaged scene/audio path wholesale.
- The PR README uses fullscreen wording for pause behavior, but the upstream helper actually tests both `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`.
- The old implementation scans stacked clients; it does not implement the desired active-window-only policy. The target must inspect `_NET_ACTIVE_WINDOW`, then require both maximize atoms on that window. Fullscreen is not the rule.

PR #1 file disposition:

| PR file | Target decision |
|---|---|
| `README-RU.md` | Historical reference only; not the target README. |
| `apply-linux-wallpaperengine-fixes.sh` | Temporary migration helper only; never run on the separate modified upstream checkout without review. |
| `build-vulkan-engine-mint.sh` | Not a target dependency manifest; it installs universal-engine libraries including FFmpeg/VA-API/DRM/PulseAudio and Slang. |
| `launch-mint-x11.sh` | Do not keep as external launcher architecture; target executable owns Xlib window and event loop. |
| `patches/linux-wallpaperengine-hdr-x11.patch` | Port only the requirement to native Vulkan format selection/checking and HDR image creation. |
| `patches/linux-wallpaperengine-x11-recursive.patch` | Reference only; the native app already owns its XID. |
| `scene.json` | Keep the target's audio-free scene version; do not merge PR audio hooks. |

## License and asset provenance

- Preserve upstream GPL-3.0 text in `COPYING.linux-wallpaperengine`.
- Preserve source copyright/license headers, third-party notices and submodule license files for retained code.
- Track scene asset provenance/licensing separately from engine source; the engine's GPL does not automatically settle scene-asset rights.
- Keep modifications and their provenance identifiable.

This is engineering guidance, not legal advice.

## Current milestone / acceptance state

| Milestone | State |
|---|---|
| Pinned upstream source import and merge history | Complete and published on integration |
| Analytic lensing/disk prototype merge | Complete on integration |
| Native Xlib/Vulkan clear-only smoke scaffolding | Implemented and target-tested |
| Present-fence static-extent validation | Passed on target GPU |
| Present-fence resize while extension is enabled | Still one targeted lifecycle gap |
| Python analytic math, material and binary format tests | Passed in PR #5 CI |
| Native C++ CPU decoders and malformed-file tests | Passed in PR #5 CI |
| Vulkan LUT uploader C++ compile/link | Passed in PR #5 CI |
| Actual target-GPU 1D LUT upload with SyncVal | Passed: 10 s, 604 frames, 0 validation errors/warnings |
| Scene Render descriptor ABI and two per-frame sets | Passed CI and exercised in diagnostic GPU path |
| Separate Post pass integrated into native app | Not implemented |
| Complete main application target build in CI | Not implemented |
| Diagnostic Scene/Post GPU timings | Measured; full sweep and focused three-repeat retest recorded |
| Deterministic scene screenshot A/B / visual acceptance | Pending |

## Safe continuation rules

1. Read `AGENTS.md`, `docs/CHAT_HANDOFF.md`, `docs/DEVELOPMENT_PLAN.md`, `docs/NATIVE_BACKEND_MIGRATION_MAP.md` and the relevant project skills.
2. Check current remote branch heads/PRs/Actions before assuming a previous SHA is still HEAD.
3. Before local commands, inspect `git status --short --branch`, `git fetch origin`, and the local/remote graph. Do not assume the user's local clone is synchronized.
4. Work on feature branches based on the current integration branch. Use ordinary commits and draft PRs; do not force-push or merge without review.
5. Preserve uncommitted changes in both `~/src/purple-hole-wallpapers` and the separate `~/src/linux-wallpaperengine` checkout. Never `reset --hard`, `clean -fdx` or overwrite either worktree.
6. Do not merge PR #2 wholesale; its history diverges substantially from integration. Port reviewed changes selectively.
7. Do not repeat already-passed static presenter tests. Keep the one extension-specific resize gap separate from the new LUT upload gate.

## Next engineering stages (updated after diagnostic GPU acceptance)

1. The two 1D image uploads passed once on the target RX 5600 XT with Synchronization Validation: 604 presents, 0 errors/warnings.
2. Complete CI and one target run for the new two-frame UBO/descriptor owner; this code was added after the successful upload test.
3. Add a diagnostic graphics pipeline that binds set 0 and samples both LUTs, then implement the analytic Scene Render fragment shader.
4. Add per-frame `RGBA16F` Scene Render targets and a distinct Post pass.
5. Integrate Xlib/Vulkan owners into the existing application lifecycle, then remove Sokol/Slang/audio and unused universal runtime features in controlled steps.
6. Add complete main-target build CI and only then run scene screenshots/A-B and per-pass GPU timing.
