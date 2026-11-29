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
- The repository is still in documentation/source-preparation stage. Exact path checks returned 404 for xmake.lua, src/app/main.cpp and root LICENSE. The upstream GPL-3.0 text is present as COPYING.linux-wallpaperengine, but the full source tree and third-party notices have not been imported. No native renderer has been implemented or built.

## Documentation preparation checkpoint

The documentation/AI-skill reconciliation was checked through commit e4f82cf933fe30a79aa8e0075eccca19542f85e3 (the handoff refresh itself is a subsequent commit). This pass added/updated the upstream import procedure, Linux Mint build-environment checklist, dependency audit and two specialized AI skills; stale Sokol/audio guidance and the unverified screenshot claim were corrected.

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

Scene assets are under scene/. Do not assume every legacy artifact is already removed. Audio is prohibited; scene.pkg is not part of the target runtime regardless of whether a legacy copy remains tracked.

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

1. Follow docs/UPSTREAM_IMPORT.md to import the pinned upstream commit while preserving existing project history; do not overwrite main or mix source import with cleanup.
2. Review GPL-3.0 and third-party notices before and during import.
4. Reproduce the pinned upstream baseline build before replacing graphics path, if feasible.
5. Build the actual dependency map in docs/DEPENDENCY_AUDIT.md.
6. Only then implement native Vulkan/Xlib in the fork and port the fixed scene.

## Workflow rules

- Read AGENTS.md, this file, DEVELOPMENT_PLAN.md and relevant skill before editing.
- Inspect current main HEAD and current file contents.
- Keep source import, baseline build, renderer replacement and dependency removal as separate commits.
- Do not claim a build, runtime, capture or test succeeded unless executed.
- Update this handoff with exact commit SHA, changed files, commands, results and unresolved issues.
