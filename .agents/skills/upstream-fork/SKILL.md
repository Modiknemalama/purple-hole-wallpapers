---
name: upstream-fork
description: Preserve upstream provenance while specializing linux-wallpaperengine into the single-scene Purple Hole Wallpapers fork.
---

# Upstream fork workflow

## Before source import

1. Read AGENTS.md, CHAT_HANDOFF.md, DEVELOPMENT_PLAN.md and DEPENDENCY_AUDIT.md.
2. Verify current main HEAD and working tree/repository tree.
3. Pin upstream repository and exact commit: AzPepoze/linux-wallpaperengine, dbc43d6447609a8845817fe0d5fb5bc473bee625.
4. Inspect upstream LICENSE and all relevant third-party notices before copying.
5. Treat Gargantua-Delta9 PR #1 as scene-specific patch provenance, not as the full engine source.
6. Audit the PR branch for excluded assets and behavior before importing: its current head still contains `scene.pkg`, `sounds/gargantua-ambient.wav` and audio references in SceneScript.
7. Review launcher semantics against the target specification. The current PR launcher checks both maximize atoms but scans all stacked client windows rather than `_NET_ACTIVE_WINDOW`; its README says fullscreen and its function/environment names are misleading. Rewrite to active-window-only before reuse.
8. Treat the PR's Sokol Vulkan backend and its universal-engine dependency installer as temporary upstream integration material, not the target's direct Vulkan architecture or runtime dependency list.

## Import requirements

- The target repository must contain its own source/build files and all required runtime assets.
- The built executable must not invoke or require a separately installed linux-wallpaperengine binary.
- Preserve upstream commit ancestry where practical. If the repository histories are unrelated, document the chosen import/merge strategy before rewriting history.
- Keep a clear mapping from each local patch to its upstream base and PR/source.
- Do not silently flatten or overwrite the user's existing project history.
- Preserve GPL-3.0 notices for copied engine source and separate scene asset licensing/provenance.

## Specialization policy

- Keep xmake at first; prune its targets as subsystems are removed.
- Target native Xlib + Vulkan 1.2. Do not retain Sokol App/GFX in the final executable.
- Keep only useful upstream algorithms that can be detached from Sokol and generic engine systems.
- No audio of any kind.
- No PKG/VFS, QuickJS, video, web, MPRIS, Wayland, generic layers or transition framework in the target runtime.
- Do not remove source directories until build targets, includes, symbols, plugin registration and runtime call sites have been traced.

## Change discipline

- Separate source import, baseline build, renderer replacement and dependency removal into distinct commits.
- Do not combine source import with broad code cleanup.
- Verify every imported revision and patch with Git history/diff.
- Update DEPENDENCY_AUDIT.md and CHAT_HANDOFF.md after material changes.
- Never claim the source tree is imported, builds or runs without direct repository/build evidence.
