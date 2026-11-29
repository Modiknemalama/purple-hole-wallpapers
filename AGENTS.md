# Instructions for AI coding agents

This repository is a single-scene Linux wallpaper renderer for GARGANTUA-Δ9, not a general-purpose Wallpaper Engine.

## Required reading

- docs/CHAT_HANDOFF.md for current state and next task.
- docs/DEVELOPMENT_PLAN.md for architecture decisions and acceptance criteria.
- docs/REFERENCE_INDEX.md for primary API references.
- Load only the relevant .agents/skills/*/SKILL.md for the subsystem being changed.

## Hard constraints

- No audio now or in the future. Do not add WAV playback, miniaudio, PulseAudio/PipeWire APIs, audio settings or audio abstractions.
- Do not add generic wallpaper loading, PKG/VFS, QuickJS, video, web, model, particle or transition systems.
- Target X11 first. Do not introduce Wayland until explicitly requested.
- Keep the implementation scene-specific and small.
- Target native Vulkan 1.2 + Xlib. Do not add Sokol App/GFX or runtime Slang to the final executable without an explicit new decision.
- Preserve useful upstream code selectively; upstream architecture is not a requirement to retain unused abstractions or dependencies.
- Prefer build-time GLSL → SPIR-V and avoid runtime shader compiler dependencies.
- Do not add VMA, vk-bootstrap, Volk, Vulkan-Hpp or render graph unless a concrete requirement is demonstrated.
- Do not change raymarch/post visual mathematics during the Vulkan API port unless the task explicitly asks for a visual change.
- Never assume fullscreen equals maximized. Pause policy requires both _NET_WM_STATE_MAXIMIZED_HORZ and _NET_WM_STATE_MAXIMIZED_VERT.
- Do not silently replace RGBA16F with RGBA8.
- Do not claim build/runtime success without running the corresponding check.

## Engineering workflow

1. Inspect current source, branch head and relevant docs before editing.
2. State the smallest change that satisfies the current stage.
3. Preserve source semantics and separate API-port changes from visual changes.
4. Add/update tests for pure SceneState math and uniform layout.
5. Build and validate shaders after shader edits.
6. Run Vulkan validation for native Vulkan renderer changes when available.
7. Record commands, results, unresolved risks and commit SHA in the handoff when the project state materially changes.

## Skill routing

- Vulkan device, swapchain, render targets, descriptors, synchronization: .agents/skills/vulkan-x11-renderer/SKILL.md
- GLSL 450 conversion, SPIR-V, uniform blocks: .agents/skills/shader-porting/SKILL.md
- Xlib, EWMH, XRandR, XInput2, desktop pause behavior: .agents/skills/x11-desktop-wallpaper/SKILL.md
- Planning, repository changes, verification and handoff: .agents/skills/project-workflow/SKILL.md
