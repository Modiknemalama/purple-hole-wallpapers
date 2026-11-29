# Instructions for AI coding agents

This repository is currently in the pre-integration preparation stage for a specialized linux-wallpaperengine fork. It is not yet a buildable application: the complete upstream source tree and root build script have not been imported. Inspect the live repository before assuming otherwise.

## Required reading
- docs/CHAT_HANDOFF.md
- docs/UPSTREAM_FORK.md
- docs/DEVELOPMENT_PLAN.md
- docs/DEPENDENCY_AUDIT.md before dependency/source deletion
- docs/REFERENCE_INDEX.md
- Relevant .agents/skills/*/SKILL.md

## Hard constraints
- No audio now or in the future: no WAV, miniaudio, PulseAudio/PipeWire APIs, audio settings or audio abstractions.
- No generic wallpaper loading, PKG/VFS, QuickJS, video, web, model, particle or transition systems in the target runtime.
- Target X11 first; do not introduce Wayland unless explicitly requested.
- Keep implementation scene-specific and small.
- Target native Vulkan 1.2 + Xlib. Sokol App/GFX and runtime Slang are excluded from the target executable.
- Reuse useful upstream code selectively; unused upstream abstractions/dependencies are not mandatory.
- Prefer build-time GLSL to SPIR-V; no runtime shader compiler dependency.
- Do not add VMA, vk-bootstrap, Volk, Vulkan-Hpp or render graph without demonstrated need.
- Do not change raymarch/post mathematics during API port unless explicitly requested.
- Fullscreen is not maximized. Pause requires both _NET_WM_STATE_MAXIMIZED_HORZ and _NET_WM_STATE_MAXIMIZED_VERT.
- Never silently replace RGBA16F with RGBA8.
- Do not claim upstream ancestry, source import, buildability, test or runtime success unless verified.
- Preserve GPL-3.0-or-later license/copyright notices before copying upstream code. Scene asset licensing is separate.

## Workflow
1. Inspect current branch head, actual repository tree and relevant docs.
2. Identify current roadmap stage and acceptance criteria.
3. Trace include/call/build/registration/asset dependencies before deleting anything.
4. Preserve source semantics; separate API port from visual changes.
5. Add tests for SceneState math and uniform layout.
6. Validate shaders with glslangValidator and spirv-val after edits.
7. Use Vulkan validation for renderer changes where available.
8. Record actual commands, results, unresolved issues and commit SHA in CHAT_HANDOFF.

## Skill routing
- Fork/import, dependency audit and handoff: .agents/skills/project-workflow/SKILL.md
- Vulkan renderer: .agents/skills/vulkan-x11-renderer/SKILL.md
- Shader/SPIR-V: .agents/skills/shader-porting/SKILL.md
- Xlib/EWMH/XRandR/XInput2: .agents/skills/x11-desktop-wallpaper/SKILL.md