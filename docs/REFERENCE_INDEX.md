# Technical references and project documentation

Expanded technical rationale and source hierarchy: [KNOWLEDGE_BASE.md](KNOWLEDGE_BASE.md).

Last curated: 2026-11-29. Prefer primary specifications and official API documentation. External agent-skill catalogs are supplemental and never authoritative for Vulkan/X11 API behavior.

## Project preparation documents

- [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md) — selected architecture, rejected alternatives, roadmap and acceptance criteria.
- [ANALYTIC_LENSING_DISK.md](ANALYTIC_LENSING_DISK.md) — approved 1D deflection LUT, broken-ray approximation and analytic disk-thickness integration.
- [DEPENDENCY_AUDIT.md](DEPENDENCY_AUDIT.md) — method for tracing source/build/runtime dependencies before removing subsystems.
- [UPSTREAM_FORK.md](UPSTREAM_FORK.md) — current fork identity, Git integration options and license gate.
- [UPSTREAM_IMPORT.md](UPSTREAM_IMPORT.md) — safe procedure for importing the pinned upstream tree while preserving history and notices.
- [BUILD_ENVIRONMENT.md](BUILD_ENVIRONMENT.md) — Linux Mint/X11 developer packages and workstation verification.
- [BASELINE_CAPTURE.md](BASELINE_CAPTURE.md) — old renderer window capture procedure and visual acceptance checklist.
- [linux-wallpaperengine-analysis.md](linux-wallpaperengine-analysis.md) — pinned upstream source analysis.
- [CHAT_HANDOFF.md](CHAT_HANDOFF.md) — current verified project state and next task.

## Vulkan

- [Vulkan specification / registry](https://registry.khronos.org/vulkan/) — normative API and extension reference.
- [Vulkan Guide](https://docs.vulkan.org/guide/latest/) — practical explanations and recommended patterns.
- [Xlib surface reference](https://docs.vulkan.org/refpages/latest/refpages/source/vkCreateXlibSurfaceKHR.html) — create VkSurfaceKHR from Xlib.
- [Vulkan synchronization examples](https://docs.vulkan.org/guide/latest/synchronization_examples.html) — barriers and dependencies; check whether examples use synchronization2 or legacy synchronization.
- [Vulkan SPIR-V guide](https://docs.vulkan.org/guide/latest/what_is_spirv.html) — shader modules and SPIR-V.
- [Khronos Vulkan samples](https://github.com/KhronosGroup/Vulkan-Samples) — focused implementation examples; do not import a framework without need.

## Shader compiler and SPIR-V

- [glslang](https://github.com/KhronosGroup/glslang) — GLSL front-end and SPIR-V generator; build-time tool.
- [Vulkan tools](https://www.vulkan.org/tools) — Khronos tools including glslang and SPIR-V tools.
- [SPIR-V Guide](https://github.com/KhronosGroup/SPIRV-Guide) — format, capabilities and validation.
- [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools) — spirv-val, spirv-dis and optimizer.
- Project rule: compile fixed GLSL stages at build time; do not embed Slang or another shader compiler in runtime.

## GPU memory

- [AMD Vulkan Memory Allocator](https://gpuopen.com/vulkan-memory-allocator/) — optional allocator helper.
- [VMA Quick Start](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/quick_start.html)
- [VMA FAQ](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/faq.html)
- VMA is not selected for initial implementation. Begin with explicit allocation and reconsider only if code evidence demonstrates a need.

## X11, desktop window, monitor and input

- [Xlib manual](https://www.x.org/docs/X11/xlib.pdf)
- [EWMH specification](https://specifications.freedesktop.org/wm/latest-single/)
- [XInput2 protocol](https://www.x.org/docs/Xi/proto.pdf)
- [XISelectEvents man page](https://man.archlinux.org/man/extra/libxi/XISelectEvents.3.en)
- [XRandR library](https://gitlab.freedesktop.org/xorg/lib/libxrandr)

## Diagnostics and build

- [RenderDoc](https://renderdoc.org/) — frame capture and inspection.
- [Radeon GPU Analyzer](https://gpuopen.com/rga/) — shader analysis.
- [xmake documentation](https://xmake.io/) — selected initial build system.
- [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)

CMake, SDL and other alternatives are not selected project dependencies. They should be revisited only if requirements change.

## Agent skills researched

Agent Skills are modular SKILL.md instructions, not executable dependencies. The repository's local skills are project-specific:
- project-workflow;
- upstream-fork;
- dependency-audit;
- x11-desktop-wallpaper;
- vulkan-x11-renderer;
- shader-porting.

External catalogs reviewed as discovery sources:
- [Agent Skills specification](https://agentskills.io/)
- [awesome-gamedev-agent-skills](https://github.com/gamedev-skills/awesome-gamedev-agent-skills)
- [j4flmao/agent-skills](https://github.com/j4flmao/agent-skills)
- [NVIDIA Agent Skills](https://docs.nvidia.com/skills)
- [VTSTech/skills](https://github.com/VTSTech/skills)

Use official specifications for API correctness. Do not copy generic skills wholesale when a small project-specific checklist is clearer.
