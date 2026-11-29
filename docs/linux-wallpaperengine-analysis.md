> **Архивное исследование — не текущая спецификация.** Документ создан до окончательного выбора архитектуры и содержит устаревшие предложения, в частности по аудио и сохранению Sokol. С 2026-11-29 целевой runtime полностью без аудио; Sokol App/GFX и runtime Slang исключены; целевой backend — native Vulkan 1.2 + Xlib. Разделы об upstream возможностях полезны только как историческая карта. Не использовать рекомендации по аудио, Sokol, зависимостям или целевой архитектуре как действующие. Актуальные решения: [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md), [UPSTREAM_FORK.md](UPSTREAM_FORK.md), [DEPENDENCY_AUDIT.md](DEPENDENCY_AUDIT.md).

# Анализ upstream linux-wallpaperengine для Purple Hole Wallpapers

> Исторический технический анализ закреплённой версии upstream. Целевые решения описаны в DEVELOPMENT_PLAN.md и KNOWLEDGE_BASE.md. Этот документ объясняет, какие части изучать и почему не следует сохранять универсальный runtime целиком.

## 1. Исходные точки

- Upstream: AzPepoze/linux-wallpaperengine.
- Изученная ревизия: dbc43d6447609a8845817fe0d5fb5bc473bee625.
- Scene source: Gargantua-Delta9 PR #1, head commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7.
- PR #1 содержит scene-specific changes, launcher и ограниченный набор upstream patches. Он не содержит полный runtime source tree.
- Цель — специализированный fork самого движка, который хранит собственный runtime и собирается самостоятельно. Это не отдельный launcher поверх установленного upstream executable.

Код upstream нельзя считать импортированным в этот репозиторий, пока в дереве не проверены src/app/main.cpp, xmake.lua, upstream LICENSE и соответствующие source directories.

## 2. Что делает upstream и что нужно нашей сцене

Upstream — универсальный Wallpaper Engine runtime для разных wallpaper types, packages, media, scripts, layers, effects, платформ и источников ресурсов. GARGANTUA-Δ9 использует более узкий путь:
- одно desktop X11 window на выбранном output;
- одна фиксированная сцена;
- два fullscreen shader pass;
- один промежуточный HDR color target;
- небольшой набор uniforms;
- pointer-driven camera/parallax и click pulse;
- обычный SDR output.

Нельзя переносить весь универсальный runtime только потому, что сцена первоначально запускалась внутри него. Сохраняем полезные независимые реализации и удаляем ненужные subsystem boundaries после dependency audit.

## 3. Upstream lifecycle и X11

Файлы для изучения на закреплённом upstream commit:
- src/app/main.cpp — CLI, startup, engine setup and lifecycle;
- src/app/frame_loop.cpp — per-frame update/render orchestration;
- src/app/platform/x11_desktop/ — desktop window, EWMH and monitor behavior;
- src/app/platform/ — platform-specific helpers;
- src/shared/graphics/backend/surface.h — surface boundary reference.

Полезно изучить алгоритмы output selection/XRandR geometry, EWMH state/type setup, pointer position через XQueryPointer, active window state, X11 window/title lookup, event loop и shutdown.

Целевой проект будет владеть native Xlib window/event loop напрямую, поскольку Sokol App не входит в целевой runtime. Можно адаптировать независимые X11 helpers, но не переносить lifecycle abstractions, требующие Sokol.

Pause rule: активное окно должно одновременно иметь _NET_WM_STATE_MAXIMIZED_HORZ и _NET_WM_STATE_MAXIMIZED_VERT. _NET_WM_STATE_FULLSCREEN не является заменой.

Click pulse может требовать XInput2 raw button events, поскольку обычные события desktop window не обязательно получает при клике по другим окнам. Использовать XI2 только для этой узкой задачи, без pointer/keyboard grabs.

## 4. Frame loop и SceneState

Upstream frame loop обновляет множество универсальных подсистем, не относящихся к сцене: media, video, generic layers, wallpaper transitions, script runtime и другие.

Целевой loop:
1. обработать X11 events;
2. получить pointer/desktop pause state;
3. вычислить clamped dt и обновить native SceneState;
4. обновить pass-specific UBOs;
5. выполнить raymarch pass;
6. выполнить post pass;
7. present;
8. обслужить resize/shutdown.

SceneState должен воспроизводить исходный SceneScript:
- phase/time update и wrap;
- dt clamp;
- pointer mapping и smoothing;
- camera azimuth/elevation;
- click pulse с duration 1.6 s и decay;
- fixed composition offset/roll;
- все uniform defaults и property mappings.

До удаления SceneScript составить таблицу каждого uniform: source expression, type, default, units, update frequency и destination UBO field. Сравнить начальное состояние и временную динамику отдельно от graphics API port.

## 5. Fixed graphics pipeline

Четыре shader stage:
- scene/shaders/singularity/raymarch.vert;
- scene/shaders/singularity/raymarch.frag;
- scene/shaders/singularity/post.vert;
- scene/shaders/singularity/post.frag.

Pipeline:
1. Raymarch пишет в RGBA16F intermediate target.
2. Post читает эту texture и выводит финальный SDR frame в swapchain.

При 1920×1080 и output scale 0.55 ожидаемый target — 1056×594. Размеры задаются напрямую в специализированном renderer; переносить generic effect graph, ping-pong pool и dynamic named render-target resolver не требуется.

Формат RGBA16F проверить на устройстве для color-attachment и sampled-image usage. Не заменять на RGBA8 без явного визуального/численного обоснования. Post shader выполняет gamma encoding; swapchain format/color space нужно выбрать без повторного gamma conversion.

В проверенных shader files нет gl_FragCoord, dFdx, dFdy или fwidth; не повторять старые предположения о pixel-exact behavior без проверки конкретной ревизии.

## 6. Почему shader backend заменяется целиком

Upstream shader path загружает source через asset resolver, обрабатывает includes и legacy GLSL, извлекает uniforms, строит Sokol shader/pipeline descriptions, использует Slang для runtime compilation в SPIR-V и создаёт Sokol GFX objects.

Удаление только slang-rt из linker settings не даст рабочего native pipeline: preprocessing, uniform reflection и Sokol binding model связаны с этим backend.

В целевой реализации:
- четыре stage явно портируются на Vulkan GLSL 450;
- vertex locations, fragment outputs, UBOs и descriptor set/binding задаются явно;
- glslangValidator компилирует SPIR-V при сборке;
- spirv-val валидирует модули;
- runtime загружает готовые SPIR-V и не содержит shader compiler.

## 7. Preliminary dependency map

Это категории для проверки, а не готовые инструкции удалить пакеты. Точные targets/link flags извлечь из pinned xmake.lua после импорта полной upstream source tree.

| Группа | Предварительное решение | Что проверить |
|---|---|---|
| Sokol App/GFX | Удалить из target runtime; заменить native Xlib/Vulkan | Window lifecycle, surface, graphics resources |
| Slang compiler/runtime | Удалить из runtime; build-time glslang | Заменить старый ShaderCompiler/Sokol binding path целиком |
| QuickJS | Удалить | SceneScript port complete; no JS entrypoints |
| PKG/VFS, Steam/workshop | Удалить | Scene assets local and installed with executable |
| Audio/miniaudio | Полностью исключить | No sound layer/assets/settings/APIs |
| FFmpeg/VA-API/video | Удалить | No video layers |
| Qt WebEngine/web | Удалить | No web wallpapers/devtools |
| MPRIS/media bridge | Удалить | No media metadata/thumbnail/spectrum |
| Wayland | Не собирать в X11-only target | No transitive platform linkage |
| Generic layer/effect system | Удалить по call graph | Keep only fixed raymarch/post path |
| Xlib/XRandR/XInput2 | Оставить используемую часть | Link only libraries used by target |
| Vulkan loader/headers | Оставить | Native Vulkan 1.2 |
| xmake | Оставить на первых этапах | Prune target rules; no simultaneous build migration |
| VMA/vk-bootstrap/Volk/SDL/GLFW | Не добавлять автоматически | Add only after demonstrated need |

Различать developer/build dependencies и runtime shared-library dependencies. glslangValidator, spirv-val, compiler toolchain and validation layers не должны становиться обязательными runtime requirements.

## 8. Git provenance and license

До source import:
- проверить upstream LICENSE и закреплённую ревизию;
- добавить upstream remote;
- выбрать воспроизводимую Git strategy, сохраняющую upstream ancestry или однозначно документирующую imported base;
- сохранить GPL-3.0 notices и copyright headers;
- отдельно проверить лицензии scene assets и third-party dependencies.

Не копировать большие объёмы исходников из PR #1 вместо полного upstream tree. Не объявлять весь репозиторий GPL-3.0 автоматически только по лицензии engine source: проверить assets отдельно.

## 9. Pinned upstream source files

- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/app/main.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/app/frame_loop.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/app/platform/x11_desktop/x11_desktop.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_backend.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_slang_compile.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_compiler.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/wallpaper/2d/layers/image/image_layer_effects.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/wallpaper/2d/layers/image/image_layer_effect_chain.cpp
- https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/xmake.lua

No audio source should be copied or linked into the target project.
