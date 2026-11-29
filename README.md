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

- Keep the full upstream `linux-wallpaperengine` history as the fork's ancestry and reference, but do not retain its universal runtime by default.
- Target renderer: native Vulkan 1.2 with Xlib/XRandR/XInput2. Sokol App/GFX is not part of the planned final runtime.
- Reuse and adapt useful upstream X11/EWMH, monitor-selection, pointer, timing, logging and lifecycle code where it can be separated from Sokol.
- Fixed scene pipeline: raymarch into an RGBA16F intermediate target at 0.55 scale, then post-process to the X11 Vulkan surface/swapchain.
- Compile the scene's small fixed shader set to SPIR-V at build time; no runtime Slang compiler.
- Keep the existing xmake build system initially, then prune its targets and dependencies alongside dead source code. Do not migrate build systems at the same time as the renderer.
- Start with direct Vulkan allocation for the small fixed resource set; add VMA only if implementation complexity or profiling justifies another dependency.
- Remove QuickJS, package/VFS loading, video, web, Wayland, MPRIS, generic scene/layer support and all audio from the final runtime where the dependency audit confirms they are unused.

This is a specialized fork, not a new unrelated application: upstream history and selected useful code remain, while the scene renderer and its runtime are deliberately narrowed to GARGANTUA-Δ9.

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
