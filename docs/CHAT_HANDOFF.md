# CHAT HANDOFF — Purple Hole Wallpapers

This file is the compact handoff for a new chat. Always re-check the live GitHub branch before editing.

## Project

- Repository: https://github.com/Modiknemalama/purple-hole-wallpapers
- Branch: main
- Goal: a self-contained, single-scene specialized fork of linux-wallpaperengine for GARGANTUA-Δ9.
- Not a separate launcher and not a greenfield unrelated application.
- Target graphics/window path: native Vulkan 1.2 + Xlib/XRandR/XInput2. Sokol App/GFX is deliberately excluded from the final executable.
- Keep xmake initially; compile fixed GLSL stages to SPIR-V at build time.
- No audio, now or ever.

## Source revisions

- Upstream engine reference: AzPepoze/linux-wallpaperengine, commit dbc43d6447609a8845817fe0d5fb5bc473bee625.
- Scene and scene-specific patches: Gargantua-Delta9 PR #1, branch fix/vulkan-hdr-camera-x11, commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7.
- PR #1 is not the full engine source tree.
- The full upstream source tree must be imported into this repository with provenance/license notices before implementation can claim to be a complete fork.
- The repository is still in documentation/source-preparation stage. Exact path checks returned 404 for xmake.lua, src/app/main.cpp and root LICENSE. The upstream GPL-3.0 text is present as COPYING.linux-wallpaperengine, but the full source tree and third-party notices have not been imported. No native renderer has been implemented or built. Latest reviewed target main HEAD after the import-procedure update: `564de200287895b9115b5e7ad58dcf2ae10aea98`.

## Local workspace constraints

- There is **no local clone** of `purple-hole-wallpapers`. Do not give commands that assume a `cd purple-hole-wallpapers` directory exists. The target repository is being inspected/updated through GitHub until a local clone is deliberately created.
- The user's local engine checkout is `~/src/linux-wallpaperengine`, and it is the **AzPepoze** C++/Sokol/xmake project pinned above. It contains user-added diagnostic/logging changes that are not necessarily committed or represented on GitHub.
- Never use `git reset`, `git clean`, force checkout or other destructive cleanup on that engine checkout. Before applying any patch, first request read-only output from `git status --short --branch`, `git remote -v`, `git rev-parse HEAD` and `git diff --stat`.
- Do not confuse the source with `Almamu/linux-wallpaperengine`, which is a separate C++ CMake/OpenGL codebase.

## PR #1 review notes

- PR #1 is still open and draft; it has 7 changed files (398 additions, 22 deletions).
- The PR branch still tracks `scene.pkg` and `sounds/gargantua-ambient.wav`; its `scene.json` still has audio-related SceneScript state/property/layer references. The target repository's current `scene/` tree has neither the package nor a sounds directory, and its current `scene/scene.json` contains no audio hooks. Do not reintroduce the PR's audio remnants.
- The PR README says pause is triggered by `_NET_WM_STATE_FULLSCREEN`, while `launch-mint-x11.sh` actually checks both `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`. Its helper names, environment variable names and comments still use “fullscreen”. It also scans every client in `_NET_CLIENT_LIST_STACKING` instead of checking `_NET_ACTIVE_WINDOW`, so it pauses for any eligible maximized window on the current desktop, not necessarily the active one. The target requirement is: inspect only `_NET_ACTIVE_WINDOW` and require both maximize atoms. Do not copy the current launcher logic or its misleading README description without correcting this.
- The PR's “native Vulkan” wording describes the upstream Sokol Vulkan backend, not a direct Vulkan renderer. Its build helper also installs FFmpeg/VA-API/DRM/PulseAudio development dependencies for the universal engine; these are not automatically target-runtime dependencies.
- The PR patches were authored against `AzPepoze/linux-wallpaperengine` commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`; that SHA was verified as the upstream `main` HEAD on 2026-11-29.

## Documentation preparation checkpoint

The initial documentation/AI-skill reconciliation was checked through commit e4f82cf933fe30a79aa8e0075eccca19542f85e3. Subsequent review confirmed the exact AzPepoze upstream pin, corrected the scene audio provenance, documented the PR #1 active-window pause mismatch and completed a file-by-file PR disposition table in `docs/UPSTREAM_FORK.md`. A static inventory of the pinned upstream `xmake.lua`, main target, plugins, test targets, submodule and high-value source entry points is now recorded in `docs/DEPENDENCY_AUDIT.md`; it is explicitly preliminary and does not claim a completed call-graph or binary audit. The import procedure now contains exact commands for creating a separate target clone and an integration branch, checking upstream main against the pinned SHA, merging unrelated histories, and resolving the sole known path conflict (`README.md`) in favor of the target README. A recursive tree comparison found 497 upstream blob files, 30 target blob files, 496 upstream-only paths, 28 target-only paths, exactly one path collision (`README.md`), and one upstream Wayland submodule. The import is still not performed; the target remains in documentation/source-preparation stage.

## Current repository state

Documentation and local AI skills:
- AGENTS.md
- docs/DEVELOPMENT_PLAN.md
- docs/REFERENCE_INDEX.md
- docs/KNOWLEDGE_BASE.md
- docs/CHAT_HANDOFF.md
- docs/BASELINE_CAPTURE.md
- docs/BUILD_ENVIRONMENT.md
- docs/DEPENDENCY_AUDIT.md
- docs/UPSTREAM_FORK.md
- COPYING.linux-wallpaperengine (upstream GPL-3.0 text)
- docs/UPSTREAM_IMPORT.md
- docs/linux-wallpaperengine-analysis.md
- .agents/skills/project-workflow/
- .agents/skills/upstream-fork/
- .agents/skills/dependency-audit/
- .agents/skills/x11-desktop-wallpaper/
- .agents/skills/vulkan-x11-renderer/
- .agents/skills/shader-porting/

Scene source/assets are under scene/. At the current target-repository HEAD, neither `scene.pkg` nor a `sounds/` directory is tracked. The separate PR #1 branch still contains both plus audio code; do not import those remnants. Audio is prohibited in the target runtime.

## Verified workstation and capture state

- Target: Linux Mint Cinnamon X11, AMD Radeon RX 5600 XT / RADV NAVI10.
- Previously used output: HDMI-A-0, 1920×1080.
- xwininfo confirmed a renderer window titled "lwe-desktop HDMI-A-0 6557", geometry 1920×1080, session-specific XID 0x4a0002e at the time.
- The command import -window <XID> was suggested, but the user has not confirmed its execution/result. Do not claim a native PNG was captured.
- Earlier user-provided 1919×1041 image is only a visual reference.
- Exact launch command, actual binary commit, matching log, observed FPS and old renderer target size are still unrecorded.
- Upstream --resolution means effect-resolution, not physical monitor resolution.

## Fixed scene behavior to preserve

- OUTPUT_SCALE = 0.55.
- At output 1920×1080, intended raymarch target = 1056×594.
- Two passes: raymarch to RGBA16F, then post to SDR swapchain.
- Post shader performs gamma encoding; avoid double gamma.
- Preserve all original shader mathematics and SceneScript timing/camera/pointer/click-pulse behavior during API port.
- Click pulse duration: 1.6 seconds.
- Pause only when active window has both _NET_WM_STATE_MAXIMIZED_HORZ and _NET_WM_STATE_MAXIMIZED_VERT. Fullscreen is not equivalent.

## Architecture exclusions

No Sokol App/GFX, Slang runtime, miniaudio/audio, QuickJS, PKG/VFS, video/FFmpeg/VA-API, Qt WebEngine, MPRIS, generic scene/layer/effect framework, Wayland in the initial target, SDL/GLFW, VMA/vk-bootstrap/Volk/Vulkan-Hpp unless a demonstrated need changes the decision.

## Next task

1. Follow the verified procedure in docs/UPSTREAM_IMPORT.md. Create a separate `~/src/purple-hole-wallpapers` clone and integration branch; do not operate inside or modify the existing `~/src/linux-wallpaperengine` checkout.
2. Confirm upstream `main` still resolves to `dbc43d6447609a8845817fe0d5fb5bc473bee625`. If it moved, stop and review the new revision.
3. Merge unrelated histories. The only expected path conflict is `README.md`; keep the target README and inspect every other conflict rather than applying a blanket strategy.
4. Review GPL-3.0 and third-party notices, then verify the source tree, target scene/docs, submodule pointer and merge ancestry.
5. Reproduce the pinned upstream baseline build before replacing graphics path, if feasible.
6. Build the actual dependency map in docs/DEPENDENCY_AUDIT.md.
7. Only then implement native Vulkan/Xlib in the fork and port the fixed scene.

## Workflow rules

- Read AGENTS.md, this file, DEVELOPMENT_PLAN.md and relevant skill before editing.
- Inspect current main HEAD and current file contents.
- Keep source import, baseline build, renderer replacement and dependency removal as separate commits.
- Do not claim a build, runtime, capture or test succeeded unless executed.
- Update this handoff with exact commit SHA, changed files, commands, results and unresolved issues.
