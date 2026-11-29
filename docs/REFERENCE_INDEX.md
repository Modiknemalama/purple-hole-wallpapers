# Техническая документация и ссылки

Статус репозитория и upstream integration: [UPSTREAM_FORK.md](UPSTREAM_FORK.md). Dependency policy/audit checklist: [DEPENDENCY_AUDIT.md](DEPENDENCY_AUDIT.md).

Расширенная база знаний, сравнение источников и правила их применения: [KNOWLEDGE_BASE.md](KNOWLEDGE_BASE.md).

Проверено: 2026-11-29. Ссылки ниже выбраны для конкретных подсистем Purple Hole Wallpapers. Предпочитать первичные спецификации и официальные API docs; поисковые статьи и agent-skill каталоги использовать только как дополнительный материал.

## Vulkan

- [Vulkan Guide — What is SPIR-V](https://docs.vulkan.org/guide/latest/what_is_spirv.html) — почему Vulkan принимает SPIR-V и какие инструменты компилируют GLSL.
- [Vulkan Guide — Rendering Pipeline](https://docs.vulkan.org/tutorial/latest/Building_a_Simple_Engine/Engine_Architecture/05_rendering_pipeline.html) — организация render passes, post-processing, synchronization; для нашего проекта использовать как учебный материал, не переносить готовую render graph архитектуру.
- [Vulkan Specification / Registry](https://registry.khronos.org/vulkan/) — нормативный источник по API и расширениям.
- [vkCreateXlibSurfaceKHR](https://docs.vulkan.org/refpages/latest/refpages/source/vkCreateXlibSurfaceKHR.html) — создание Vulkan surface из Xlib Window.
- [VK_KHR_xlib_surface](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_xlib_surface.html) — Xlib surface extension.

## Shader compiler и SPIR-V

- [Khronos glslang](https://github.com/KhronosGroup/glslang) — официальный GLSL front-end и SPIR-V generator; glslangValidator используется при сборке.
- [Vulkan tools](https://www.vulkan.org/tools) — каталог Khronos tools, включая glslang и SPIR-V tools.
- [SPIR-V guide](https://github.com/KhronosGroup/SPIRV-Guide) — формат, capabilities и validation.
- [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools) — spirv-val, spirv-dis, optimizer.

Правило проекта: compile GLSL at build time; не встраивать Slang или другой shader compiler в runtime.

## GPU memory

- [AMD Vulkan Memory Allocator](https://gpuopen.com/vulkan-memory-allocator/) — обзор VMA, версия 3.3.0 указана в официальной странице на дату проверки.
- [VMA Quick Start](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/quick_start.html) — порядок создания allocator после VkInstance/PhysicalDevice/Device.
- [VMA FAQ](https://gpuopen-librariesandsdks.github.io/VulkanMemoryAllocator/html/faq.html) — когда VMA нужен и когда можно обойтись ручным allocation.

## X11, desktop window, monitor, input

- [Xlib manual (X.Org PDF)](https://www.x.org/docs/X11/xlib.pdf) — окна, события, properties, event loop.
- [Extended Window Manager Hints (EWMH)](https://specifications.freedesktop.org/wm/latest-single/) — _NET_WM_WINDOW_TYPE_DESKTOP, _NET_WM_STATE_BELOW, _NET_WM_STATE_STICKY, _NET_WM_STATE_SKIP_TASKBAR, _NET_WM_STATE_SKIP_PAGER, maximize/fullscreen states.
- [XInput2 protocol specification (X.Org PDF)](https://www.x.org/docs/Xi/proto.pdf) — raw input events.
- [XISelectEvents man page](https://man.archlinux.org/man/extra/libxi/XISelectEvents.3.en) — event masks and selection API.
- [XInput2 raw events implementation notes](https://fossies.org/dox/xscreensaver-6.17/xinput_8c_source.html) — practical example of selecting XI_RawButtonPress on root; secondary implementation reference.
- [XRandR project](https://gitlab.freedesktop.org/xorg/lib/libxrandr) — monitor/output API and headers.

## Alternatives evaluated

- [Sokol](https://github.com/floooh/sokol) — compact C headers; its own README labels Vulkan backend experimental. Keep as an alternative, not the selected baseline.
- [SDL3 Vulkan API](https://wiki.libsdl.org/SDL3/CategoryVulkan) — SDL window/surface integration; useful if cross-platform windowing becomes a requirement.
- [SDL3 CreateWindow](https://wiki.libsdl.org/SDL3/SDL_CreateWindow) — Vulkan-capable window flags and pixel-size behavior.
- [CMake tutorial](https://cmake.org/cmake/help/latest/guide/tutorial/index.html) — project targets, dependencies, custom shader build steps, tests and install rules.

## Agent skills researched

Agent Skills are modular SKILL.md instruction files, not executable dependencies. The project keeps small local skills under .agents/skills/ so a new AI chat can load only the guidance needed for its current task.

Reviewed candidates:

- [awesome-gamedev-agent-skills — shader-programming](https://github.com/gamedev-skills/awesome-gamedev-agent-skills/tree/main/skills/disciplines/shader-programming) — useful general GLSL math and shader-debugging guidance. It is engine-neutral and its examples target GLSL 330/ES, not Vulkan GLSL 450, so it must not be treated as the authority for descriptor layouts or SPIR-V.
- [j4flmao/agent-skills — Vulkan](https://www.skills.sh/j4flmao/agent-skills/vulkan) — a Vulkan-specific skill exists, but the inspected public listing exposes only a short overview; it was not copied into the project as an unverified technical reference.
- [j4flmao/agent-skills](https://github.com/j4flmao/agent-skills) — large cross-domain collection; use as a discovery catalog and inspect the complete skill before adoption.
- [NVIDIA Agent Skills](https://docs.nvidia.com/skills) — official catalog, but CUDA/Omniverse/robotics workflows are mostly outside this project's scope.
- [Agent Skills specification](https://agentskills.io/) — portable SKILL.md structure and conventions.
- [VTSTech/skills](https://github.com/VTSTech/skills) — broad reusable agent skill collection; most topics are not specific enough to this small renderer.

The local project skills are deliberately authored for this codebase and point back to official references. They are not copied from the external repositories.
