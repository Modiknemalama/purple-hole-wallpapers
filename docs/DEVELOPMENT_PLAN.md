# План разработки Purple Hole Wallpapers

Дата решения: 2026-11-29  
Цель: собственная специализированная форк-реализация linux-wallpaperengine, запускающая GARGANTUA-Δ9 без отдельной установки upstream.

## 1. Границы проекта

Текущий первый шаг — Stage 0, протокол в [BASELINE_CAPTURE.md](BASELINE_CAPTURE.md). До завершения Stage 0 не менять математику сцены. Сам native screenshot 1920×1080 уже получен; запускная метаинформация ещё уточняется.

Это именно форк кодовой базы linux-wallpaperengine, а не новый renderer с нуля и не launcher-обёртка. Мы сохраняем работающую архитектуру upstream, затем последовательно специализируем её под одну заранее известную сцену. Ветка/репозиторий проекта должны содержать весь необходимый runtime и собираться самостоятельно.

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

1. Закрепить upstream remote и базовый commit; зафиксировать лицензию, NOTICE/third-party notices и происхождение каждого переносимого изменения.
2. Получить полный исходный код upstream в собственном репозитории, сохранив Git history либо документированную базовую точку и возможность сравнения с upstream.
3. Перенести scene-specific изменения из Gargantua-Delta9 PR #1: camera limits, HDR named render target, recursive X11 window lookup и launcher behavior. Не считать PR полным деревом исходников: в нём изменено только 7 файлов.
4. Собрать и запустить форк без зависимости от внешнего бинарника upstream.
5. Построить dependency map для main target, runtime subsystems, plugins, assets, build options и platform backends.
6. Удалять по одной функциональной группе: отключить в build, удалить call sites/API, удалить зависимости, обновить тесты/документацию, собрать и проверить сцену.
7. Graphics path уже имеет конкретное обоснование для замены: Sokol Vulkan остаётся экспериментальным и даёт недостаточно контроля над нужными нам frame pacing/present поведением. Целевой путь — собственный прямой Vulkan backend; upstream Sokol implementation сохраняется в истории/базовой точке, но не как обязательная часть итогового runtime.

### Что сохраняем в первую очередь

- C++20 codebase, xmake build и структуру target-ов до обоснованного изменения build system;
- полезные части upstream X11, monitor/output selection, EWMH, pointer/input и timing; graphics abstraction Sokol не является обязательной для сохранения;
- X11 desktop backend, monitor/output selection и EWMH integration;
- frame loop, frame limiter, timing, event handling и lifecycle;
- source provenance, logger, signal/lifecycle helpers, timing/frame limiter и другие небольшие независимые utilities после проверки зависимостей;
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

### Подтверждённая upstream основа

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
- В Sokol issue #1542 среди недостающих swapchain возможностей перечислен HDR для Linux+Vulkan. Это HDR вывод через swapchain, а не поддержка float intermediate texture. Для нашей сцены нужен RGBA16F intermediate target, но SDR финальный вывод.
- Открытый Vulkan TODO issue #1391 перечисляет дальнейшую работу над barrier system, allocator integration/VMA, multi-swapchain passes и native resource injection. Это сигнал о продолжающемся развитии backend, а не доказательство конкретной ошибки на RX 5600 XT.

Следовательно, корректная формулировка не «Sokol не работает на Linux» — Linux Vulkan backend существует. Риск в том, что он официально экспериментальный, его presentation controls ограничены, а проекту нужна предсказуемая работа на одном известном target. Серьёзный frame-pacing caveat из документации относится к Windows+NVIDIA; его нельзя выдавать за уже установленную проблему RADV/NAVI10.

Ссылки на первичные источники: [Sokol README](https://github.com/floooh/sokol#core-libraries), [sokol_app.h feature/platform matrix](https://github.com/floooh/sokol/blob/master/sokol_app.h), [Sokol issue #1391](https://github.com/floooh/sokol/issues/1391), [Sokol issue #1542](https://github.com/floooh/sokol/issues/1542).

**Решение проекта:** не включать Sokol App/GFX в целевой runtime. Реализовать узкий native Xlib + Vulkan 1.2 backend для двух фиксированных fullscreen passes. Использовать текущую upstream реализацию как источник алгоритмов и поведения, а не как архитектурную зависимость.


### Build strategy

Сохранять xmake на начальном этапе. Удалять target dependencies вместе с неиспользуемыми исходниками. Переход на CMake не является целью сам по себе и не должен смешиваться с удалением графического backend.

Итоговый target не должен линкуется с Sokol или Slang runtime. Шейдеры сцены (четыре GLSL stage) переводятся на Vulkan GLSL 450 и компилируются в SPIR-V при сборке с glslangValidator; spirv-val используется как build/test tool. На целевой системе остаются Vulkan loader/driver и X11 библиотеки.

VMA не включать автоматически: для одного RGBA16F target на каждый frame slot, небольшого числа UBO/vertex resources и swapchain objects сначала использовать явное Vulkan memory allocation. Добавить VMA только при подтверждённой пользе.


### Предварительные target boundaries

Финальную структуру определять после dependency audit. Не создавать параллельный набор `src/platform/x11` и `src/renderer/vulkan`, если соответствующие модули upstream уже выполняют нужные функции. Предпочитать адаптацию существующих модулей с сохранением понятной истории изменений.

## 4. X11 desktop integration внутри upstream fork

Не создавать отдельную Xlib-платформу рядом с upstream. Базовый код уже содержит `src/app/platform/x11_desktop/`, platform/layer backend и интеграцию оконного цикла с Sokol app. Сначала исследовать существующий путь создания desktop window и выбора output.

План адаптации:

- сохранить текущую реализацию X11 desktop window и менять её только для подтверждённых проблем Cinnamon;
- проверить EWMH window type/state, stacking, geometry и поведение на нескольких outputs;
- использовать уже существующий XRandR/output selection, если он покрывает нужный сценарий;
- оставить pointer source `x11` и существующий input path, если они корректно работают;
- исправление рекурсивного поиска окна и чтения `_NET_WM_NAME`/legacy `WM_NAME` из PR #1 перенести в соответствующий upstream module;
- правило pause-on-maximize реализовать в текущем platform/app lifecycle, не вводить отдельный внешний watcher, если это можно сделать внутри приложения.

Семантика паузы остаётся согласованной: активное окно должно иметь одновременно `_NET_WM_STATE_MAXIMIZED_HORZ` и `_NET_WM_STATE_MAXIMIZED_VERT`. Не подменять это `_NET_WM_STATE_FULLSCREEN`.

## 5. Vulkan rendering path внутри форка

Vulkan уже используется upstream через Sokol GFX backend. Не создавать вручную второй instance/device/swapchain/command scheduler. Использовать текущие graphics abstractions, пока не найдено конкретное ограничение, которое нельзя устранить внутри существующего backend.

Задачи по графике:

1. Проследить путь создания Sokol device/backend до Vulkan и определить, где задаются format, usage и lifetime render targets.
2. Перенести HDR patch из PR #1 в актуальный fork: RGBA16F только для нужного именованного offscreen target; не переводить автоматически все промежуточные ping-pong buffers в HDR.
3. Проверить fallback формата и диагностические сообщения на RX 5600 XT / RADV.
4. Сохранить существующий механизм render pass / effect chain и named target, используемый raymarch → post.
5. Проверить, что 0.55 scale применяется к нужному эффекту, а не к физическому окну или swapchain.
6. Использовать upstream diagnostics/render observer для проверки фактических размеров и форматов target-ов.
7. Изменять Vulkan backend напрямую только если Sokol abstraction не позволяет реализовать требуемое поведение или обнаружена ошибка backend.

Точные Vulkan image layouts, semaphores, fences и swapchain ownership остаются ответственностью существующего Sokol backend. Не дублировать их в scene-specific коде.

## 6. Shader passes и shader toolchain

Не переводить шейдеры автоматически на Vulkan GLSL 450 и не вводить независимую glslang build pipeline до проверки того, как закреплённый upstream загружает и компилирует shader passes.

Сначала:

- проследить `pass_loader`, `shader_pass`, shader compiler и Sokol pipeline creation;
- определить фактический shader language/toolchain на pinned commit;
- сохранить существующий механизм descriptor/sampler binding и uniform updates;
- проверить оба pass-а на неизменённом shader source;
- перенести только необходимые shader compatibility fixes из исходной сцены/PR;
- сравнить intermediate raymarch target и финальный post output с baseline.

Если шейдеры требуют изменений для Vulkan backend, вносить их в формате, который поддерживает существующий shader pipeline. Любая замена Slang/glslang или runtime/build-time compilation — отдельное архитектурное решение после dependency audit.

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

На первом этапе сохранять upstream xmake project и существующие build targets. Не переводить проект на CMake одновременно с вырезанием подсистем: это усложнит диагностику и потерю воспроизводимости. Сначала добиться чистой сборки pinned upstream base, затем удалять опции и зависимости по результатам dependency audit.

Для каждой удаляемой функции проверять:
- source file inclusion и conditional build options в `xmake.lua`;
- direct/transitive includes и link libraries;
- plugin loading/registration и dynamic symbols;
- runtime call sites, CLI/config flags и asset paths;
- debug/release различия и generated sources.

Сохранять отдельные smoke checks для shader compilation, X11 backend и Vulkan/Sokol initialization. Build-time tools не должны оставаться runtime dependencies.

### Тесты и GPU проверки

Переиспользовать upstream diagnostics, render observer, pass tracing и GPU timing до тех пор, пока они полезны. Добавлять узкие unit tests для scene state и camera/pulse math после отделения этой логики от SceneScript.

Проверки целевой сцены:
- raymarch target использует ожидаемый RGBA16F format;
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

### Этап 1 — получить полный fork build

- проверить remote/branch/base commit и Git provenance;
- получить полный upstream source tree на pinned commit в собственном репозитории;
- перенести scene-specific изменения из PR #1;
- добиться чистой сборки debug и release существующим xmake;
- запустить сцену из fork binary, без внешнего upstream executable.

Готово, когда fork самостоятельно собирается и запускает GARGANTUA-Δ9 с тем же результатом, что и reference build.

### Этап 2 — dependency audit

- построить карту source files → build targets → libraries → runtime features;
- проверить зависимости SceneScript, image/effect chain, X11 desktop backend и shader passes;
- разделить обязательные shared modules и кандидаты на удаление;
- составить безопасный порядок удаления.

Готово, когда каждый кандидат имеет подтверждённый список зависимостей и тест после удаления.

### Этап 3 — специализация runtime

- оставить одну фиксированную сцену и только используемые assets;
- удалить generic package/workshop loading, если локальная загрузка сцены не зависит от него;
- заменить только действительно ненужные универсальные layer/effect paths;
- перенести SceneScript в C++ после сверки uniform values и поведения;
- оставить CLI, diagnostics и lifecycle, необходимые для desktop wallpaper.

Готово, когда сцена запускается из фиксированного локального layout, а удалённые функции не оставляют dangling dependencies.

### Этап 4 — последовательное удаление подсистем

Удалять отдельными коммитами: audio; video/media; web; MPRIS; Wayland; ненужные layer types; package/VFS и прочие общие функции. После каждой группы — build, launch, screenshot и runtime smoke test.

Готово, когда release build не линкует и не требует исключённые библиотеки, а сцена сохраняет поведение.

### Этап 5 — стабилизация и производительность

- проверить HDR target и оба shader pass-а;
- 0.55 render scale и 60 FPS pacing;
- pause/resume по maximize atoms;
- monitor resize/hotplug;
- длительный запуск;
- GPU timestamps и CPU timing.

Готово, когда нет регрессий, ошибок validation/diagnostics и подтверждена стабильная производительность.

### Этап 6 — установка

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

- Не переписывать существующие frame loop, graphics backend, X11 integration и resource lifetime без доказанной причины; специализировать их в форке.
- Не добавлять sound/audio subsystem.
- Не вводить абстракции для несуществующих типов слоёв.
- Не начинать с GUI или settings editor.
- Не добавлять Wayland, Windows, macOS до готового X11 renderer.
- Не оптимизировать шейдер до воспроизводимого эталона и GPU timing.
- Не заменять Sokol/Vulkan backend на новый прямой Vulkan renderer без измеримого технического основания и отдельного решения.
- Не терять upstream Git provenance, GPL-3.0 notices и лицензии third-party компонентов при переносе/удалении кода.
- Не менять алгоритм шейдеров одновременно с переносом API: сначала port, потом отдельные visual changes.

## 12. Технические источники

См. REFERENCE_INDEX.md. Важные первичные источники — Vulkan Specification/Guide, Khronos glslang и SPIR-V tools, AMD VMA, Xlib/XInput2, EWMH, XRandR, Sokol и SDL3 (для сравнения вариантов).
