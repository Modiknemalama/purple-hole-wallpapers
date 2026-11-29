# Purple Hole Wallpapers

A dedicated, scene-specific Linux wallpaper renderer for GARGANTUA-Δ9.

This is not a general-purpose Wallpaper Engine replacement. It will implement only the runtime required by this one scene.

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

- C++20 and CMake.
- Xlib + XRandR + XInput2 for the X11 desktop window, monitor selection and pointer/click input.
- Direct Vulkan 1.2, without Sokol or SDL in the first implementation.
- Vulkan Memory Allocator (VMA) for GPU resource allocation.
- GLSL-to-SPIR-V compilation at build time with glslangValidator and SPIR-V validation.
- Two fixed render passes: raymarch into an RGBA16F target at 0.55 scale, then post-process to the swapchain.
- No audio, QuickJS, PKG/VFS, generic scene loader, video or web layers.

This is a focused implementation plan, not an existing renderer. No application source code has been written yet.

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
