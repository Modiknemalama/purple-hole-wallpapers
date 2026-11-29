---
name: dependency-audit
description: Trace and remove unused linux-wallpaperengine subsystems and dependencies safely for the fixed GARGANTUA-Δ9 runtime.
---

# Dependency audit skill

## Required reading

- AGENTS.md
- docs/DEVELOPMENT_PLAN.md
- docs/DEPENDENCY_AUDIT.md
- docs/CHAT_HANDOFF.md

## Audit method

For each library or subsystem:
1. Locate xmake target declarations, package rules, source lists and conditional flags.
2. Search includes and public headers.
3. Trace referenced symbols, registrations, factories and plugin loading.
4. Trace runtime call sites, CLI/config values and asset paths.
5. Identify transitive link/runtime dependencies.
6. Mark build-only, runtime, optional debug/test or unused.
7. Make one focused removal/replacement.
8. Reconfigure/build/test and inspect the resulting executable dependencies.

Do not use folder names as proof that a subsystem is unused. Shared helpers may be used by the remaining path.

## Project-specific decisions

- No audio, including stubs or future-facing abstractions.
- Sokol App/GFX replaced by native Xlib + Vulkan.
- Runtime Slang replaced by build-time glslangValidator and spirv-val.
- QuickJS, PKG/VFS, video, web, MPRIS, Wayland and generic scene/layer systems are out of scope.
- Xlib and Vulkan are core. XRandR is required for named output geometry. XInput2 is conditional on global click pulse.
- Keep xmake until the target is stable.
- Do not add VMA, SDL, GLFW, Volk, vk-bootstrap or Vulkan-Hpp without demonstrated need.

## Completion evidence

A dependency is removed only when:
- no target/build reference remains;
- no source include/symbol/plugin/runtime path remains;
- no shared library is linked or loaded at runtime;
- the application still builds and passes its relevant smoke tests.

Record evidence and commit in docs/DEPENDENCY_AUDIT.md. Never claim a successful build or runtime test that was not run.
