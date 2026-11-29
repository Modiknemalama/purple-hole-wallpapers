# Purple Hole Wallpapers

A scene-specialized fork of [linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine), tailored to run GARGANTUA-Δ9.

The project retains the upstream engine as its implementation base. The goal is to turn that codebase into a standalone, maintainable fork: preserve and adapt working platform, graphics, resource and frame-loop code; progressively remove unrelated general-purpose features; and specialize scene loading and runtime behavior for GARGANTUA-Δ9. This is not a from-scratch renderer and not a wrapper that requires a separately installed upstream executable.

## Project contents

- scene/ — source scene definition, shaders, materials, effects and preview assets.
- docs/linux-wallpaperengine-analysis.md — historical study of the upstream runtime.
- docs/DEVELOPMENT_PLAN.md — current architecture decisions, alternatives and roadmap.
- docs/REFERENCE_INDEX.md — concise index of technical references.
- docs/KNOWLEDGE_BASE.md — expanded developer knowledge base, source hierarchy and Agent Skills catalog review.
- docs/CHAT_HANDOFF.md — compact handoff document for a new AI chat.
- docs/BASELINE_CAPTURE.md — reproducible old-renderer screenshot procedure and acceptance checklist.
- .agents/skills/ — project-specific instructions for AI coding agents.

The original scene.pkg package and ambient WAV were removed. The new application will not load PKG files and will never implement audio. The original source history remains available in Git.

## Current architecture direction

- Fork the upstream C++20 linux-wallpaperengine codebase at a pinned revision; keep upstream as a remote/reference and preserve attribution and GPL-3.0 obligations.
- Retain the existing Sokol application/graphics integration and Vulkan backend initially. Do not replace it with a new direct-Vulkan renderer unless profiling or a concrete limitation justifies that change.
- Retain and adapt the existing X11 desktop/window, monitor, input, event-loop, frame-pacing and graphics-resource systems rather than reimplementing them.
- Specialize the runtime around the known GARGANTUA-Δ9 scene: fixed scene assets, its raymarch/post passes, HDR target behavior and native C++ scene state where replacing SceneScript is justified.
- Remove unrelated capabilities incrementally, only after tracing source/build/runtime dependencies and confirming the scene no longer needs them.
- The result must build and run from this repository alone; it must not shell out to or require a separately installed upstream linux-wallpaperengine.
- Audio is permanently excluded. Other removal targets include generic package/workshop loading, arbitrary scene/layer types, video, web and optional integrations where they are not needed by this scene.

## Source revision

Scene files originated from:

- Repository: https://github.com/Modiknemalama/Gargantua-Delta9
- Branch: fix/vulkan-hdr-camera-x11
- Commit: 34bac7b1662ef22ba31f9f7e76cb706983fb34d7
- Pull request: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1

Runtime-only removals in this repository do not modify the source repository.

## Start here

1. Read AGENTS.md.
2. Read docs/CHAT_HANDOFF.md.
3. Read docs/DEVELOPMENT_PLAN.md.
4. Complete docs/BASELINE_CAPTURE.md before renderer implementation.
5. Read docs/KNOWLEDGE_BASE.md when choosing or changing a technology.
6. Load the relevant skill from .agents/skills/ before implementing a subsystem.
