# План разработки Purple Hole Wallpapers

Дата решения: 2026-11-29  
Цель: собственная специализированная форк-реализация linux-wallpaperengine, запускающая GARGANTUA-Δ9 без отдельной установки upstream.

## 1. Границы проекта

Текущий этап — подготовка документации и интеграция исходной базы. Через xwininfo подтверждено отдельное окно старого renderer геометрией 1920×1080, но успешный PNG capture через import -window пока не подтверждён. Предоставленное ранее изображение 1919×1041 — визуальный reference, а не native baseline. Stage 0 открыт: точная команда запуска, фактический build commit, runtime log, FPS и проверенный PNG ещё не собраны. До воспроизведения исходной сборки не менять математику сцены.

Это форк кодовой базы linux-wallpaperengine, а не независимый проект и не launcher-обёртка. Цель — получить прослеживаемую upstream историю и сохранить сцену, полезные X11/utility компоненты и проверенную логику; graphics abstraction Sokol сознательно заменяется небольшим native Vulkan renderer. Ветка/репозиторий должны содержать весь необходимый runtime и собираться самостоятельно.

Базовая точка исследования: AzPepoze/linux-wallpaperengine, commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`. PR [Gargantua-Delta9 #1](https://github.com/Modiknemalama/Gargantua-Delta9/pull/1) содержит только изменения сцены, launcher и два патча к upstream — это не полный исходный код движка. Полный runtime берётся из указанного upstream commit, а PR служит источником scene-specific изменений и проверенных исправлений.

### Входит в проект

- X11 desktop window, привязанный к выбранному монитору;
- Vulkan renderer;
- два фиксированных fullscreen pass: raymarch и post;
- точный перенос SceneScript в C++;
- cursor parallax и click pulse;
- пауза рендера по согласованному правилу максимизированного окна;
- минимальный CLI, логирование, корректное завершение;
- установка приложения вместе с ресурсами сцены.

### Не входит и не планируется

- **звук любого вида**: нет WAV, audio engine, miniaudio, audio controls или будущей аудиоподдержки;
- Wallpaper Engine PKG/VFS и загрузчик произвольных сцен;
- QuickJS и выполнение JavaScript;
- видео, FFmpeg, web layers, Qt WebEngine;
- MPRIS, media bridge, audio spectrum;
- Wayland в первой версии;
- редактор сцены, универсальная система материалов и динамический effect graph;
- переключение между несколькими wallpaper и transition compositor.

Сцена остаётся исходным набором reference assets. Runtime-конфигурация будет фиксированной и типизированной, а не будет читать все JSON как универсальный формат.

## 2. Стратегия форка и сохранения upstream

### Принцип

Не переписывать полезные upstream подсистемы без причины, но и не сохранять абстракции только ради формального сходства с upstream. Цель — минимальный runtime для одной сцены. Если абстракция добавляет зависимость, ограничивает управление Vulkan/X11 или приносит универсальные функции, которые сцене не нужны, её следует удалить или заменить небольшим специализированным кодом.

Порядок работы:

1. Текущий репозиторий пока не имеет подтверждённой upstream Git ancestry и не содержит полного upstream source tree. При локальной интеграции закрепить upstream remote/base commit и сохранить GPL-3.0-or-later license, copyright notices и provenance.
2. Интегрировать полный upstream source tree с проверяемой связью истории: предпочтительно настоящий Git fork/upstream ancestry; альтернатива — явный merge commit или документированный subtree import. Не утверждать, что история уже связана.
3. Перенести scene-specific изменения из Gargantua-Delta9 PR #1: camera limits, HDR named render target, recursive X11 window lookup и launcher behavior. Не считать PR полным деревом исходников: в нём изменено только 7 файлов.
4. Собрать и запустить форк без зависимости от внешнего бинарника upstream.
5. Построить dependency map для main target, runtime subsystems, plugins, assets, build options и platform backends.
6. Удалять по одной функциональной группе: отключить в build, удалить call sites/API, удалить зависимости, обновить тесты/документацию, собрать и проверить сцену.
7. Graphics path имеет конкретное обоснование для замены: Vulkan backend Sokol официально экспериментальный, а project target выигрывает от прямого контроля над present/frame pacing и resource lifetimes. Целевой путь — собственный native Vulkan backend; upstream Sokol implementation остаётся в истории/базовой точке, но не в итоговом runtime.

### Что сохраняем в первую очередь

- C++20 codebase, xmake build и структуру target-ов до обоснованного изменения build system;
- полезные и независимые части upstream X11, monitor/output selection, EWMH, pointer/input и timing;
- logger, signal handlers, frame limiter, clock and small lifecycle utilities only where they can be detached from Sokol and generic engine context;
- алгоритмы/данные upstream для named render targets и shader passes как reference, но не Sokol GFX abstraction и не универсальный 2D layer/effect runtime;
- проверенные upstream fixes, пока не доказана необходимость их переписать.

### Что специализируем

- запуск только локальной сцены GARGANTUA-Δ9;
- фиксированную структуру слоёв и shader passes;
- загрузку только реально необходимых scene assets;
- параметры raymarch/post и HDR target;
- SceneScript заменять нативным C++ состоянием только после сверки uniform-ов и временной логики;
- CLI и конфигурацию — оставить только нужные параметры, сохранив полезные диагностики.

### Что удаляем после dependency audit

- звук целиком: audio engine, miniaudio, audio files, controls, APIs и audio-related build dependencies;
- Steam/workshop и произвольную загрузку/извлечение Wallpaper Engine packages, если assets сцены полностью локализованы;
- video/FFmpeg/VA-API/DRM media paths;
- web wallpapers и Qt WebEngine helper;
- MPRIS/media bridge;
- generic 3D model, text, particle и прочие layer types, если сцена их не использует;
- Wayland backend в целевом X11-only варианте;
- generic transitions, presets, property UI и прочие features, не нужные фиксированной сцене.

Удаление не означает массово вырезать каталоги по названию. Для каждого кандидата сначала найти include/call graph, build target ownership, plugin registration, runtime entry points и asset references. Shared code сохранять, если оно требуется оставшейся сценой.

## 3. Базовая архитектура форка

### Подтверждённая upstream основа (исследованный snapshot; ещё не импортирован)

На закреплённом commit `dbc43d6447609a8845817fe0d5fb5bc473bee625` upstream использует:

- C++20 и xmake;
- Sokol app/GFX с Vulkan backend;
- X11 desktop integration в `src/app/platform/x11_desktop/`;
- общие frame loop / frame limiter / engine context;
- 2D scene runtime, image layers, effects и shader passes;
- QuickJS для SceneScript;
- miniaudio, media/video dependencies, cJSON, LZ4 и другие библиотеки для универсальных возможностей.

Это означает, что upstream предоставляет исходную логику и reference implementation, но не готовую целевую архитектуру. Для одной фиксированной сцены мы сознательно удаляем Sokol App/GFX и строим небольшой native Xlib + Vulkan runtime. Сохраняем полезные части upstream там, где их можно отделить без протаскивания универсальных subsystem dependencies.

### Почему не оставляем Sokol Vulkan

Проверка актуальных материалов Sokol на 2026-11-29:

- Официальный README всё ещё помечает Vulkan backend в `sokol_gfx.h` как experimental.
- В `sokol_app.h` Linux+Vulkan перечислен как поддерживаемый target, но с общей пометкой highly experimental; серьёзная frame-pacing проблема отдельно указана для Windows+NVIDIA с FIFO, а swap interval отмечен как неподдерживаемый на Vulkan.
- В upstream `linux-wallpaperengine` на изученном commit Sokol зафиксирован на `662761bc242382216f8d508cde3d5ee317cc34f3` (2026-08-17), а не на текущей версии Sokol.
- На том же upstream commit `xmake.lua` линкует `slang-compiler` и `slang-rt`; `shader_backend.cpp` передаёт исходные строки в `shader_slang_compile.cpp`, который компилирует GLSL в SPIR-V во время выполнения. У GARGANTUA-Δ9 четыре фиксированных shader stage, поэтому этот runtime compiler/cache можно заменить build-time glslang compilation.
- В Sokol issue #1542 среди недостающих swapchain возможностей перечислен HDR для Linux+Vulkan. Это HDR вывод через swapchain, а не поддержка float intermediate texture. Для нашей сцены нужен RGBA16F intermediate target, но SDR финальный вывод.
- Открытый Vulkan TODO issue #1391 перечисляет дальнейшую работу над barrier system, allocator integration/VMA, multi-swapchain passes и native resource injection. Это сигнал о продолжающемся развитии backend, а не доказательство конкретной ошибки на RX 5600 XT.

Следовательно, корректная формулировка не «Sokol не работает на Linux» — Linux Vulkan backend существует. Риск в том, что он официально экспериментальный, его presentation controls ограничены, а проекту нужна предсказуемая работа на одном известном target. Серьёзный frame-pacing caveat из документации относится к Windows+NVIDIA; его нельзя выдавать за уже установленную проблему RADV/NAVI10.

Ссылки на первичные источники: [Sokol README](https://github.com/floooh/sokol#core-libraries), [sokol_app.h feature/platform matrix](https://github.com/floooh/sokol/blob/master/sokol_app.h), [Sokol issue #1391](https://github.com/floooh/sokol/issues/1391), [Sokol issue #1542](https://github.com/floooh/sokol/issues/1542).

**Решение проекта:** не включать Sokol App/GFX в целевой runtime. Реализовать узкий native Xlib + Vulkan 1.2 backend для двух фиксированных fullscreen passes. Использовать текущую upstream реализацию как источник алгоритмов и поведения, а не как архитектурную зависимость.


### Build strategy

В исследованном upstream snapshot присутствует xmake.lua, но в текущем репозитории его пока нет. После импорта сохранить xmake на начальном этапе. Удалять target dependencies вместе с неиспользуемыми исходниками. Slang runtime compiler и `slang-compiler`/`slang-rt` не должны попадать в итоговый target. Переход на CMake не является целью сам по себе и не должен смешиваться с удалением графического backend.

Итоговый target не должен линкуется с Sokol или Slang runtime. Шейдеры сцены (четыре GLSL stage) переводятся на Vulkan GLSL 450 и компилируются в SPIR-V при сборке с glslangValidator; spirv-val используется как build/test tool. На целевой системе остаются Vulkan loader/driver и X11 библиотеки.

VMA не включать автоматически: для одного RGBA16F target на каждый frame slot, небольшого числа UBO/vertex resources и swapchain objects сначала использовать явное Vulkan memory allocation. Добавить VMA только при подтверждённой пользе.


### Предварительные target boundaries

Финальную структуру определять после dependency audit. Пока upstream source tree не импортирован, не создавать отдельный параллельный skeleton и не объявлять приложение собираемым. Native Xlib window and direct Vulkan renderer are deliberate parts of the target design; create compact modules for them instead of retaining Sokol App/GFX. Upstream X11 algorithms and utility functions may be extracted/adapted where they do not depend on Sokol lifecycle.

## 4. X11 desktop integration

Целевой runtime использует native Xlib напрямую, потому что Sokol App не будет частью итоговой архитектуры. При этом не обязательно писать всю X11 логику заново: изучить и адаптировать независимые алгоритмы из upstream `src/app/platform/x11_desktop/`, output selection и pointer source.

Требования:

- создать собственное Xlib desktop window для выбранного RandR output;
- установить до map EWMH properties: `_NET_WM_WINDOW_TYPE_DESKTOP`, `_NET_WM_STATE_BELOW`, `_NET_WM_STATE_STICKY`, `_NET_WM_STATE_SKIP_TASKBAR`, `_NET_WM_STATE_SKIP_PAGER`;
- primary output по умолчанию, `--output HDMI-A-0` для явного выбора;
- использовать существующий upstream код/идеи для XRandR geometry, рекурсивного поиска X11 окон и чтения `_NET_WM_NAME` с fallback на `WM_NAME`, если он может быть отделён от Sokol lifecycle;
- cursor position получать через XQueryPointer, преобразовывать в локальные координаты output и передавать в SceneState;
- click pulse получать через XI2 raw button press на root без grab; если XI2 недоступен — оставить сцену работоспособной без click pulse;
- pause only when active window has both `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`. Не использовать `_NET_WM_STATE_FULLSCREEN` как замену.

Window lifecycle и event loop будут небольшими и принадлежат нашему приложению. Не сохранять Sokol App только для получения окна/callbacks. Проверять реальное поведение на Cinnamon X11.

## 5. Native Vulkan renderer

### Выбранный путь

Использовать Vulkan 1.2 напрямую через Vulkan loader/headers и Xlib surface. Sokol GFX/App не входят в целевой runtime. Причина — не утверждение, что Sokol вообще не работает на Linux, а его официальный статус experimental для Vulkan, ограниченные presentation controls и желание иметь полный контроль над форматом targets, synchronization, frame pacing и swapchain для одной фиксированной сцены.

### Renderer scope

Ограничить renderer только двумя fullscreen passes:

1. Raymarch fragment shader пишет в intermediate image размером output × 0.55, формат `VK_FORMAT_R16G16B16A16_SFLOAT`, если формат поддерживает color attachment + sampled image usage.
2. Post-process pass читает эту image и пишет в swapchain image.

На 1920×1080 целевой intermediate target — 1056×594. Использовать фиксированную fullscreen geometry/triangle, не вводить scene graph или render graph.

### Vulkan object lifecycle

- instance + `VK_KHR_surface` + `VK_KHR_xlib_surface`;
- `VkSurfaceKHR` из native Xlib Display/Window;
- physical device и graphics/present queue family, совместимые с этой surface;
- logical device + `VK_KHR_swapchain`;
- query format features до создания RGBA16F target; не делать молчаливый fallback на RGBA8;
- traditional render passes/framebuffers для Vulkan 1.2 baseline;
- per-frame command buffer, fence и acquire/render semaphores;
- два frames-in-flight с отдельным intermediate target на frame slot;
- post pass обязательно читает target того же frame slot, который был заполнен raymarch pass;
- явные image layout transitions и resource lifetime;
- обработка resize, `VK_ERROR_OUT_OF_DATE_KHR`, `VK_SUBOPTIMAL_KHR` и корректное завершение.

Для этого фиксированного набора ресурсов начать с явных `vkAllocateMemory`/memory type selection. Не добавлять VMA, vk-bootstrap, Volk, Vulkan-Hpp или render graph заранее. Добавить helper только если код/тесты покажут реальную сложность или повторяющийся boilerplate.

Post shader уже выполняет gamma encoding. Выбрать совместимый UNORM surface format/color space так, чтобы не получить двойную gamma conversion. HDR intermediate image не означает HDR display swapchain.

### Diagnostics

В debug build включать Khronos validation layer при наличии. Логировать GPU, driver, Vulkan version, graphics/present queue, surface format, present mode, intermediate format и размеры. Использовать timestamp queries для raymarch и post раздельно. Validation errors и synchronization warnings блокируют этап.

## 6. Shader passes и shader toolchain

В целевой сцене только два фиксированных fullscreen pass-а. Не переносить upstream runtime shader compiler целиком.

- Использовать исходные GLSL stage файлы сцены как математический источник.
- Явно перевести четыре stage-файла на Vulkan GLSL 450: explicit locations, descriptor set/binding, typed UBOs, fragment output.
- Сохранить математику raymarch/post без художественных изменений.
- Компилировать GLSL в SPIR-V на build-time через `glslangValidator -V --target-env vulkan1.2`.
- Проверять модули через `spirv-val --target-env vulkan1.2`.
- Не линковать Slang runtime и не компилировать shader source во время работы приложения.
- UBO layout считать бинарным интерфейсом: std140, явные alignas/offsetof/static_assert; не полагаться на случайный layout glm::vec3.
- Сохранить source semantics `uRes = output_resolution × 0.55` для обоих shader uniforms на первом этапе; проверить aspect/UV orientation на диагностическом градиенте.
- Не допустить double gamma: post shader уже содержит gamma encoding.

Сравнивать сначала raymarch intermediate, затем итоговый post frame с baseline. Shader math changes делать отдельным изменением, не совмещать с API port.
 
## 7. SceneState — нативная замена SceneScript

В C++ перенести только алгоритм сцены:

- phase и cycle speed;
- нормализованные координаты курсора;
- smoothing через 1-exp(-dt*5);
- azimuth/elevation камеры;
- camera distance/drift;
- click pulse с длительностью 1.6 секунды;
- расчёт offset, roll, shadow radius, glitch;
- uniform values для обоих pass-ов.

Сохранить source semantics:
- dt clamp: 0.0001..0.05;
- phase += dt*speed/16, wrap [0,1);
- pointer mapping [-1,1];
- click pulse quadratic decay;
- OUTPUT_SCALE = 0.55.

Звук, sound property, audio layer, WAV и любые audio-related controls удалить. Никаких audio stubs или абстракций на будущее.

## 8. Сборка и тестирование

### Build system

На первом этапе сохранять xmake как уже знакомую систему сборки, но перестроить `xmake.lua` под native Vulkan target. Не собирать и не линковать весь upstream engine в итоговом target. CMake не вводить одновременно с заменой renderer; решение о смене build system принять отдельно позднее.

Для каждой удаляемой функции проверять:
- source file inclusion и conditional build options в `xmake.lua`;
- direct/transitive includes и link libraries;
- plugin loading/registration и dynamic symbols;
- runtime call sites, CLI/config flags и asset paths;
- debug/release различия и generated sources.

Сохранять smoke checks для shader compilation, Xlib window creation и Vulkan initialization/present. `glslangValidator` и `spirv-val` — build/test tools; runtime не должен зависеть от Slang.

### Тесты и GPU проверки

Переиспользовать только независимые upstream logger/timing/diagnostic helpers, если они не тянут Sokol или generic engine dependencies. Добавлять узкие unit tests для scene state и camera/pulse math после отделения этой логики от SceneScript.

Проверки целевой сцены:
- native Vulkan raymarch target использует ожидаемый RGBA16F format;
- post pass читает именно именованный target raymarch;
- render scale действительно 0.55 и размеры согласованы с baseline;
- фактические uniforms и их обновление соответствуют source SceneScript;
- screenshot readback сравнивается с эталоном;
- GPU/CPU timings и FPS записываются до оптимизации.

Не вводить второй renderer или самостоятельный frame scheduler для тестирования.

## 9. Этапы работ и критерии завершения

### Этап 0 — эталон сцены

- сохранить screenshot текущего рабочего результата на 1920×1080;
- зафиксировать параметры запуска, FPS и текущую конфигурацию;
- проверить, как выглядит сцена при scale 0.55.

Готово, когда есть visual reference и параметры сравнения. Сам screenshot уже получен; недостающие run metadata ещё нужно зафиксировать.

### Этап 1 — подготовить fork source base

- закрепить upstream remote и commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`;
- внести полный upstream source tree в историю собственного репозитория, сохранив происхождение и GPL-3.0 notices;
- перенести scene-specific изменения PR #1 в отдельные commits;
- не делать Sokol обязательным build target итогового приложения.

Готово, когда полная исходная база доступна в Git и можно сравнивать форк с upstream, даже если финальный executable ещё не собран.

### Этап 2 — dependency audit и выбор минимальных модулей

- построить карту source files → build targets → libraries → runtime features;
- выделить независимые X11/window, monitor, input, logging, signal и timing utilities;
- явно отметить исключаемые Sokol App/GFX, Slang runtime compiler и generic scene/effect abstractions;
- проверить, какие upstream helpers можно перенести без зависимостей от Sokol, QuickJS, VFS и других generic modules;
- составить список внешних runtime и build-time dependencies.

Готово, когда целевой набор зависимостей документирован и не содержит неподтверждённых обязательных библиотек.

### Этап 3 — native Xlib + Vulkan bring-up

- native Xlib desktop window и RandR output selection;
- Vulkan instance/surface/device/queue/swapchain;
- clear/present loop, resize и shutdown;
- validation layers на RX 5600 XT / RADV;
- X11 EWMH stacking и desktop behavior на Cinnamon.

Готово, когда самостоятельный native Vulkan fork target стабильно present-ит на целевой машине без Sokol.

### Этап 4 — fixed scene renderer и SceneState

- добавить два native Vulkan fullscreen pass-а;
- RGBA16F raymarch target и post-process output;
- build-time GLSL → SPIR-V pipeline;
- перенести camera/phase/pointer/click math из SceneScript в C++;
- сравнить intermediate и финальные screenshot с baseline.

Готово, когда сцена визуально и по интерактивности совпадает с исходной в согласованных условиях.

### Этап 5 — последовательное удаление подсистем

Удалять отдельными коммитами: Sokol App/GFX; runtime Slang compiler; audio; video/media; web; MPRIS; Wayland; QuickJS; unused layer types; package/VFS; generic effect graph и прочие общие функции. После каждой группы — build, launch, screenshot и runtime smoke test.

Готово, когда release build не линкует и не требует исключённые библиотеки, а сцена сохраняет поведение.

### Этап 6 — стабилизация и производительность

- проверить HDR target и оба shader pass-а;
- 0.55 render scale и 60 FPS pacing;
- pause/resume по maximize atoms;
- monitor resize/hotplug;
- длительный запуск;
- GPU timestamps и CPU timing.

Готово, когда нет регрессий, ошибок validation/diagnostics и подтверждена стабильная производительность.

### Этап 7 — установка

- install layout для fork binary и bundled scene resources;
- .deb для Linux Mint/Ubuntu base;
- desktop autostart только после проверки lifecycle;
- не требовать upstream executable, Steam или отдельной установки Wallpaper Engine.

Готово, когда чистая установка запускает fork как самостоятельное приложение.
 
## 10. Основные риски

| Риск | Что проверять |
|---|---|
| Cinnamon по-своему обрабатывает desktop window | EWMH window type/state, stacking, desktop icons |
| XRandR output geometry меняется | RandR events, hotplug, output name |
| XI2 raw events недоступны | graceful fallback без click pulse |
| RGBA16F не поддержан как color attachment | format feature query до pipeline creation |
| Double gamma | UNORM/SRGB format + shader gamma output |
| UV/Y inversion | screenshot и контрольный gradient |
| UBO padding mismatch | std140 layout tests/static_assert |
| Offscreen target race между frames | target per frame slot + fences |
| pause logic ловит fullscreen вместо maximized | проверять строго оба maximize atoms |
| scene source assets не нужны runtime | удалять только после проверки визуального совпадения |

## 11. Что не делать

- Не тащить Sokol App/GFX или Slang runtime только ради сохранения upstream архитектуры.
- Не переносить generic frame loop и resource graph целиком, если фиксированной сцене достаточно небольшого native loop.
- Не добавлять sound/audio subsystem.
- Не вводить абстракции для несуществующих типов слоёв.
- Не начинать с GUI или settings editor.
- Не добавлять Wayland, Windows, macOS до готового X11 renderer.
- Не оптимизировать шейдер до воспроизводимого эталона и GPU timing.
- Не добавлять Sokol обратно как graphics abstraction без подтверждённого преимущества для целевой Linux/RADV конфигурации.
- Не терять upstream Git provenance, GPL-3.0 notices и лицензии third-party компонентов при переносе/удалении кода.
- Не менять алгоритм шейдеров одновременно с переносом API: сначала port, потом отдельные visual changes.

## 12. Технические источники

См. REFERENCE_INDEX.md. Важные первичные источники — Vulkan Specification/Guide, Khronos glslang и SPIR-V tools, AMD VMA, Xlib/XInput2, EWMH, XRandR, Sokol Vulkan status and issue tracker (для обоснования отказа от него), а также Vulkan/Xlib specifications.



### Проверка импорта исходников (2026-11-29)

Рекурсивное сравнение Git trees закреплённого upstream и целевого main показало:

- upstream: 497 blob-файлов, 57 каталогов;
- target: 30 blob-файлов;
- 496 upstream-only путей;
- 28 target-only путей;
- единственное совпадение путей — корневой `README.md`;
- один upstream gitlink: `third_party/wlr-protocols` → `bf4fc79abc359eea5a0edec0ac6d4a2b2955f82a`.

Подготовлена точная процедура в `docs/UPSTREAM_IMPORT.md`: отдельный clone в `~/src/purple-hole-wallpapers`, отдельная integration branch, проверка SHA upstream main, merge unrelated histories и разрешение только ожидаемого конфликта README в пользу целевого проекта. Команды не затрагивают существующий `~/src/linux-wallpaperengine`.

**Важно:** это preflight и документация. Git merge/import не выполнялся, upstream source tree по-прежнему отсутствует в target. Бинарная сборка и native renderer отсутствуют. Следующий реальный шаг требует выполнить процедуру в отдельном локальном clone и проверить результат; нельзя выдавать текущую документацию за выполненный импорт.

## Фактический статус текущего checkout (2026-11-29)

Проверено по GitHub main 2026-11-29 (перед каждой новой работой перепроверять актуальный HEAD):

- В репозитории находятся документация, локальные Agent Skills, каталог scene/ и текст upstream GPL-3.0 в COPYING.linux-wallpaperengine.
- В корне отсутствует xmake.lua; полный upstream src/, third_party/ и build configuration ещё не импортированы.
- Upstream ancestry ещё не интегрирована/не подтверждена. Техническую связь истории следует установить при source import; не заявлять её заранее.
- Upstream revision dbc43d6447609a8845817fe0d5fb5bc473bee625 исследована через исходники GitHub; это reference/base pin, а не утверждение о наличии её файлов в текущем checkout.
- Scene PR #1 содержит scene-specific changes и несколько patches, но не полную кодовую базу.
- Renderer не реализован; сборка/запуск целевого приложения не проверялись.

Подробный план интеграции: [UPSTREAM_FORK.md](UPSTREAM_FORK.md). Правила проверки зависимостей: [DEPENDENCY_AUDIT.md](DEPENDENCY_AUDIT.md).
