# Purple Hole Wallpapers

A scene-specialized fork of [linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine), tailored to run GARGANTUA-Δ9.

The goal is to make the fork itself own and build the complete scene runtime. It is not an unrelated launcher wrapper and must not require a separately installed upstream executable. The project keeps upstream provenance and selectively adapts useful code, while replacing the universal Sokol graphics path with a compact native Vulkan renderer.

## Repository contents

- scene/ — scene definition, shaders, materials/effects and visual reference assets.
- docs/linux-wallpaperengine-analysis.md — pinned upstream runtime analysis.
- docs/DEVELOPMENT_PLAN.md — architecture decisions, alternatives and roadmap.
- docs/UPSTREAM_FORK.md — upstream source integration, Git provenance and license gate.
- docs/DEPENDENCY_AUDIT.md — dependency tracing/removal procedure and current audit status.
- docs/UPSTREAM_IMPORT.md — safe import procedure for the pinned full upstream source and its Git history.
- docs/BUILD_ENVIRONMENT.md — Linux Mint/X11 developer workstation preparation.
- docs/REFERENCE_INDEX.md — technical reference index.
- docs/KNOWLEDGE_BASE.md — technical knowledge base and source hierarchy.
- docs/CHAT_HANDOFF.md — current project state and next task for a new AI chat.
- docs/BASELINE_CAPTURE.md — old-renderer baseline procedure and acceptance checklist.
- .agents/skills/ — project-specific instructions for AI coding agents.

The repository is currently in documentation/source-preparation stage. The complete upstream source tree has not yet been verified as imported, and no new renderer has been implemented or built. Do not treat this repository as buildable until its own source tree and build target are present and tested.

## Target architecture

- Base source: AzPepoze/linux-wallpaperengine, pinned analysis commit dbc43d6447609a8845817fe0d5fb5bc473bee625.
- Scene-specific source and patches: Gargantua-Delta9 PR #1, commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7. The PR is not the complete engine source.
- Target graphics/window stack: native Vulkan 1.2 + Xlib, with XRandR and narrowly scoped XInput2.
- Sokol App/GFX is not part of the final executable.
- Fixed pipeline: raymarch into an RGBA16F intermediate target at 0.55 scale, then post-process to the X11 Vulkan swapchain.
- Compile the four fixed shader stages to SPIR-V at build time; no runtime Slang compiler.
- Keep xmake initially and prune its targets/dependencies alongside source removal.
- Start with direct Vulkan allocation; add VMA only if implementation evidence justifies it.
- No audio of any kind, now or in the future.
- No PKG/VFS, QuickJS, video, web, MPRIS, Wayland, generic layer system or transition framework in the target runtime.

## Source and asset provenance

The scene files originated from:
- Repository: https://github.com/Modiknemalama/Gargantua-Delta9
- Branch: fix/vulkan-hdr-camera-x11
- Commit: 34bac7b1662ef22ba31f9f7e76cb706983fb34d7
- Pull request: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1

PR #1 is an open draft and is not a clean, audio-free scene export. At its current head it still tracks `scene.pkg` and `sounds/gargantua-ambient.wav`; its `scene.json` also retains `lastSound`, the `sound` user property and an audio-layer lookup. None of these are permitted in the target runtime. The current `purple-hole-wallpapers` tree contains the scene source under `scene/`, but does not track `scene.pkg` or a `sounds/` directory, and its current `scene/scene.json` has no audio hooks. Do not import the PR package or audio-related SceneScript code as-is; if package contents are needed, inspect and rebuild them without audio.

Engine source and scene asset licensing must be reviewed separately. The pinned upstream GPL-3.0 license text is preserved in COPYING.linux-wallpaperengine; source copyright headers and third-party notices must also be retained when importing code.

## Start here

1. Read AGENTS.md.
2. Read docs/CHAT_HANDOFF.md.
3. Read docs/DEVELOPMENT_PLAN.md, docs/UPSTREAM_IMPORT.md and docs/DEPENDENCY_AUDIT.md.
4. Prepare the workstation using docs/BUILD_ENVIRONMENT.md.
5. Complete docs/BASELINE_CAPTURE.md before visual renderer comparison.
6. Load the relevant .agents/skills/*/SKILL.md before implementation.
