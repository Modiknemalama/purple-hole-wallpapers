# План разработки Purple Hole Wallpapers

Дата решения: 2026-11-29  
Цель: собственная специализированная форк-реализация linux-wallpaperengine, запускающая GARGANTUA-Δ9 без отдельной установки upstream.

## 1. Границы проекта

Текущий первый шаг — Stage 0, протокол в [BASELINE_CAPTURE.md](BASELINE_CAPTURE.md). До воспроизводимого эталонного кадра не менять математику сцены и не начинать shader port.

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

Не переписывать уже существующие подсистемы до тех пор, пока аудит не покажет, что они мешают целевой реализации. Сначала получить полный воспроизводимый fork build на закреплённом upstream commit, затем убирать лишнее небольшими проверяемыми сериями изменений.

Порядок работы:

1. Закрепить upstream remote и базовый commit; зафиксировать лицензию, NOTICE/third-party notices и происхождение каждого переносимого изменения.
2. Получить полный исходный код upstream в собственном репозитории, сохранив Git history либо документированную базовую точку и возможность сравнения с upstream.
3. Перенести scene-specific изменения из Gargantua-Delta9 PR #1: camera limits, HDR named render target, recursive X11 window lookup и launcher behavior. Не считать PR полным деревом исходников: в нём изменено только 7 файлов.
4. Собрать и запустить форк без зависимости от внешнего бинарника upstream.
5. Построить dependency map для main target, runtime subsystems, plugins, assets, build options и platform backends.
6. Удалять по одной функциональной группе: отключить в build, удалить call sites/API, удалить зависимости, обновить тесты/документацию, собрать и проверить сцену.
7. Только после минимизации и измерений решать, нужно ли заменять конкретный участок Sokol/Vulkan или X11 реализации собственным кодом.

### Что сохраняем в первую очередь

- C++20 codebase, xmake build и структуру target-ов до обоснованного изменения build system;
- Sokol app/GFX и существующий Vulkan backend;
- X11 desktop backend, monitor/output selection и EWMH integration;
- frame loop, frame limiter, timing, event handling и lifecycle;
- существующую GPU resource/pipeline abstraction, shader compilation path и diagnostics;
- 2D image layer/effect chain и named render targets, необходимые для двух проходов сцены;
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

Это означает, что текущая задача — не создавать Xlib window и Vulkan swapchain заново, а определить минимальный набор существующих upstream модулей, который обслуживает GARGANTUA-Δ9.

### Build strategy

Сохранять xmake на начальном этапе. Сначала получить чистую сборку базового форка и затем уменьшать `xmake.lua` вместе с исходным кодом. Переход на CMake не является целью сам по себе и не должен смешиваться с удалением подсистем.

Sokol не удалять заранее: это существующий graphics/app layer upstream. Возможную замену оценивать отдельно по измеримому требованию — например, недоступная функция Vulkan, ошибка backend или доказанная потеря производительности.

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

CMake + C++20. Для разработки — Ninja. Зависимости искать через CMake imported targets/pkg-config, не хардкодить пути конкретной машины.

Shader compile — custom commands CMake, с зависимостями от исходного GLSL и версии compiler. При отсутствии glslangValidator сборка должна завершаться понятной ошибкой, а не пропускать shader build молча.

### Тесты без тяжёлого framework

CTest и небольшие unit test executable для чистой математики SceneState:
- phase wrap;
- dt clamp;
- pointer normalization;
- smoothing;
- camera angle clamp;
- pulse start/end;
- output size × 0.55;
- uniform packing/offsets.

### GPU проверки

- Vulkan validation clean;
- первый pass действительно пишет в RGBA16F;
- второй pass читает именно target текущего frame slot;
- screenshot readback для сравнения с эталоном;
- GPU timestamp queries отдельно для raymarch и post;
- CPU frame-time / FPS / dropped-frame counters.

Не оптимизировать до измерения. Не менять raymarch step count или shader algorithm ради производительности без отдельного согласования.

## 9. Этапы работ и критерии завершения

### Этап 0 — эталон сцены

- сохранить screenshot текущего рабочего результата на 1920×1080;
- зафиксировать параметры запуска, FPS и текущую конфигурацию;
- проверить, как выглядит сцена при scale 0.55.

Готово, когда есть воспроизводимый visual reference и параметры сравнения.

### Этап 1 — skeleton и build

- CMake, C++20, logging, CLI;
- проверка наличия X11/Vulkan dev dependencies;
- compile shader toolchain smoke test.

Готово, когда чистый checkout собирается одной документированной командой; аудио и старые runtime libraries не требуются.

### Этап 2 — X11 desktop window

- выбрать RandR output;
- создать окно;
- задать EWMH desktop properties;
- корректно разместить его под обычными окнами и на всех virtual desktops;
- опрос cursor;
- XI2 raw button event;
- pause check по двум maximize atoms.

Готово, когда окно ведёт себя как wallpaper на Cinnamon, не перехватывает ввод и корректно выбирает HDMI-A-0.

### Этап 3 — Vulkan bring-up

- instance, surface, physical/logical device;
- swapchain;
- clear color и present;
- resize и shutdown;
- validation layers.

Готово, когда стабильный чистый present loop на целевой видеокарте.

### Этап 4 — shader toolchain

- перевести четыре shader stages на Vulkan GLSL;
- UBO/descriptor layouts;
- compile + spirv-val;
- загрузить shader modules и создать pipeline.

Готово, когда все четыре stage компилируются и validation не сообщает ошибок pipeline/descriptor interface.

### Этап 5 — raymarch pass

- fullscreen geometry;
- RGBA16F target;
- raymarch UBO;
- screenshot/readback.

Готово, когда картинка первого прохода визуально соответствует raymarch output исходной сцены, HDR значения выше 1 не обрезаются.

### Этап 6 — post pass

- sampled image descriptor;
- post UBO;
- swapchain output;
- gamma/format verification.

Готово, когда полный кадр сравним с исходной сценой; нет двойного gamma, перевёрнутого UV или смещённого aspect ratio.

### Этап 7 — SceneState

- перенести camera/phase/pointer/click math;
- сверить все uniform values с исходным JS на одинаковых dt/input;
- добиться идентичного поведения.

Готово, когда сцена анимируется и реагирует на курсор/клики как исходная.

### Этап 8 — производительность и устойчивость

- реальный 0.55 target;
- 60 FPS pacing;
- pause/resume;
- monitor resize/hotplug;
- длительный запуск;
- GPU timestamps и CPU timing.

Готово, когда нет утечек/validation errors, корректное возобновление и стабильная производительность.

### Этап 9 — установка

- install layout для binary + bundled scene shaders/resources;
- .deb для Linux Mint/Ubuntu base;
- desktop autostart/systemd user service — только после проверки жизненного цикла;
- AppImage исследовать отдельно.

Готово, когда чистая установка не требует клонирования исходного Wallpaper Engine или отдельного скачивания сцены.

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
