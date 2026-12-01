# Instructions for AI coding agents

This repository is a single-scene Linux wallpaper renderer fork in active development for GARGANTUA-Δ9. It must become a self-contained specialized fork of linux-wallpaperengine, not an external launcher wrapper or a general-purpose Wallpaper Engine.

## Upstream identity

- The source project for this fork is [AzPepoze/linux-wallpaperengine](https://github.com/AzPepoze/linux-wallpaperengine), pinned at `dbc43d6447609a8845817fe0d5fb5bc473bee625`.
- Do not substitute [Almamu/linux-wallpaperengine](https://github.com/Almamu/linux-wallpaperengine): it is a different C++ codebase with a different build and graphics architecture.
- Treat Gargantua-Delta9 PR #1 as scene/patch provenance, not as the engine source tree.

## Required reading

- docs/CHAT_HANDOFF.md for current verified state and next task.
- docs/DEVELOPMENT_PLAN.md for architecture decisions and acceptance criteria.
- docs/DEPENDENCY_AUDIT.md before removing or replacing dependencies.
- docs/REFERENCE_INDEX.md and docs/KNOWLEDGE_BASE.md for technical sources.
- Load only the relevant .agents/skills/*/SKILL.md for the subsystem being changed.

## Hard constraints

- No audio now or in the future. Do not add WAV playback, miniaudio, PulseAudio/PipeWire APIs, audio settings or audio abstractions.
- Do not add generic wallpaper loading, PKG/VFS, QuickJS, video, web, model, particle or transition systems.
- Target X11 first. Do not introduce Wayland until explicitly requested.
- Keep the implementation scene-specific and small.
- Target native Vulkan 1.2 + Xlib. Do not add Sokol App/GFX or runtime Slang to the final executable without an explicit new decision.
- Preserve useful upstream code selectively; upstream architecture is not a requirement to retain unused abstractions or dependencies.
- Prefer build-time GLSL to SPIR-V and avoid runtime shader compiler dependencies.
- Keep xmake initially; do not combine build-system migration with renderer replacement.
- Do not add VMA, vk-bootstrap, Volk, Vulkan-Hpp, SDL, GLFW or render graph unless a concrete requirement is demonstrated.
- Do not change raymarch/post visual mathematics during the Vulkan API port unless the task explicitly asks for a visual change.
- Current user-approved visual refactor: replace runtime raymarching for lensing and disk thickness with a 1D impact-parameter deflection LUT and analytic disk integration. Keep two passes and preserve the separate post pass; retain the old raymarch shader as an A/B reference until validated.
- Keep one HDR RGBA16F Scene Render image per frame slot. The separate Post pass must sample the same frame slot's HDR image; never cross-pair in-flight frames. Scene→Post dependencies must cover whole-image reads; do not use framebuffer-local BY_REGION scope for arbitrary texture sampling.
- Analytic disk core must use the ordered CPU-reference Gaussian-coordinate quadrature; do not collapse a whole annulus interval to one midpoint. Keep the node ordering increasing in path distance for either sign of d.y and carry one T across all intervals and both legs.
- The current presenter has an opt-in analytic Scene→HDR→Post→swapchain smoke path. It is not yet attached to the main application lifecycle; the main executable still uses upstream Sokol/Slang.
- Keep the smooth analytic core in `scene_analytic.frag` and `analytic_disk_quadrature.glsl` paired with the CPU reference. Preserve ordered nodes and one transmittance across all intervals and both broken-ray legs.
- Do not silently replace RGBA16F with RGBA8.
- Never assume fullscreen equals maximized. Pause policy requires both _NET_WM_STATE_MAXIMIZED_HORZ and _NET_WM_STATE_MAXIMIZED_VERT.
- Do not claim source import, build, runtime, screenshot capture or test success without direct evidence.

## Engineering workflow

1. Inspect current source tree, branch HEAD and relevant docs before editing.
2. Identify the current roadmap stage and its acceptance criteria.
3. State the smallest change that satisfies the current stage.
4. Preserve source semantics and separate API-port changes from visual changes.
5. Add/update tests for pure SceneState math and uniform layout.
6. Build and validate shaders after shader edits.
7. Run Vulkan validation for native Vulkan renderer changes when available.
8. Record commands, results, unresolved risks and commit SHA in the handoff when project state materially changes.

## Skill routing

- Upstream source import/provenance: .agents/skills/upstream-fork/SKILL.md
- Dependency tracing/removal: .agents/skills/dependency-audit/SKILL.md
- Vulkan device, swapchain, render targets, descriptors, synchronization: .agents/skills/vulkan-x11-renderer/SKILL.md
- GLSL 450 conversion, SPIR-V, uniform blocks: .agents/skills/shader-porting/SKILL.md
- Xlib, EWMH, XRandR, XInput2, desktop pause behavior: .agents/skills/x11-desktop-wallpaper/SKILL.md
- Planning, repository changes, verification and handoff: .agents/skills/project-workflow/SKILL.md


## Current repository source boundary

- The active integration branch is published as integration/upstream-azpepoze-dbc43d6 and contains the pinned imported C++20/xmake source tree. The default main branch remains an older docs/scene-preparation line; do not confuse the two.
- The working branch `work/native-lut-binary-loader` is a review branch based on integration. It adds strict LUT readers, Vulkan 1D uploads, two-frame descriptors/UBOs, HDR RGBA16F targets, Post descriptors, and an analytic Scene→Post smoke shader. It is not merged into integration; PR #5 remains Draft.
- Last confirmed code-bearing CI checkpoint [#46697266510](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46697266510) passed the Python/reference tests, native C++ LUT reader, Vulkan LUT uploader compile, GLSL/SPIR-V, Xlib and diagnostic Vulkan harness builds. Later commits add background-direction regression tests and a production Scene shader compile step; their current-head CI result is not yet confirmed. The RX 5600 XT has run the prior diagnostic analytic Scene→HDR→Post path and timestamp sweeps under Synchronization Validation (0 reported errors/warnings). GPU/CPU numerical equivalence, updated-head visual acceptance and main-application integration remain pending.
- The main linux-wallpaperengine executable still uses the upstream Sokol App/GFX and runtime Slang path. Native Vulkan/Xlib owners and probes remain separate from the production application renderer.
- `scene_analytic.frag` selects `outgoingDirection` for lensed background lookups and `rayDirection` for direct rays, and ports the active legacy multi-scale starfield (seed 7.3, four hash-grid levels, cluster boosts, tint/twinkle/spikes). The legacy nebula/atmosphere remain omitted because disabled in the default material. New tests and a production shader CI compile gate are present; updated-head CI and target-GPU visual verification remain pending.
- Do not infer the workstation clone's branch, HEAD or dirty state from GitHub. Inspect the local target clone before any local build or destructive action.
