# План разработки Purple Hole Wallpapers

Дата решения: 2026-11-29  
Цель: отдельное Linux-приложение, запускающее только сцену GARGANTUA-Δ9.

## 1. Границы проекта

Текущий первый шаг — Stage 0, протокол в [BASELINE_CAPTURE.md](BASELINE_CAPTURE.md). До воспроизводимого эталонного кадра не менять математику сцены и не начинать shader port.

Это не форк с сохранением универсальности linux-wallpaperengine. Мы пишем специализированный runtime для одной заранее известной сцены.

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

## 2. Сравнение архитектурных направлений

Оценка учитывает конкретную задачу: X11 wallpaper window, два shader pass, HDR intermediate target, одна сцена, Linux-first. Это инженерная оценка для данного проекта, а не универсальный рейтинг библиотек.

### Вариант A — прямой Vulkan + Xlib

**Состав:** Xlib, XRandR, XInput2, Vulkan loader/headers, VMA, glslangValidator для build-time shader compilation.

Преимущества:
- полный контроль над X11 window properties и EWMH;
- полный контроль над swapchain, форматами изображений, render passes, barriers и синхронизацией;
- никакого экспериментального backend слоя между приложением и Vulkan;
- легко убрать все подсистемы, не относящиеся к сцене;
- не нужен SDL/Sokol runtime.

Недостатки:
- больше стартового кода: instance/device/surface/swapchain, command buffers, fences, semaphores, descriptors;
- необходимо аккуратно реализовать resize, out-of-date swapchain и resource lifetime;
- ошибки синхронизации и image layout становятся нашей ответственностью.

**Оценка:** лучший вариант для целевого специализированного приложения. Объём Vulkan кода ограничен двумя фиксированными проходами, поэтому цена прямого API оправдана контролем.

### Вариант B — SDL3 + Vulkan

Преимущества:
- готовые окно, event loop и создание Vulkan surface;
- единый API для событий и размеров окна;
- SDL3 предоставляет SDL_Vulkan_CreateSurface и получение instance extensions.

Недостатки:
- desktop wallpaper semantics всё равно требуют X11/EWMH-интеграции;
- для monitor-specific window placement, свойств окна и XI2 raw events придётся получать native X11 handles и обращаться к Xlib;
- появляется ещё одна крупная библиотека, но значительная часть её абстракций нам не нужна;
- SDL window manager behavior нужно отдельно проверять на Cinnamon.

**Оценка:** хороший путь, если позднее понадобится несколько платформ. Для строго X11 приложения добавляет слой, который не устраняет основную платформенную работу.

### Вариант C — Sokol App + Sokol GFX (Vulkan backend)

Преимущества:
- компактный API и меньше boilerplate;
- upstream linux-wallpaperengine уже использует Sokol, поэтому часть архитектуры знакома;
- Sokol умеет отделять GFX от window/application glue.

Недостатки:
- официальный Sokol README обозначает Vulkan backend как experimental;
- Sokol GFX не предоставляет общий shader language: всё равно нужен совместимый shader toolchain;
- нестандартное desktop window поведение потребует собственного platform glue;
- при проблеме с HDR formats, resource transitions или surface lifecycle придётся разбираться одновременно с Vulkan и внутренностями backend.

**Оценка:** не выбирать как базу первой версии. Можно вернуться к нему только при наличии конкретного измеримого преимущества и успешного прототипа на нужном Vulkan backend.

### Вариант D — OpenGL/GLX

Преимущества:
- значительно меньше boilerplate;
- зрелая X11 интеграция;
- легко запустить два fullscreen pass.

Недостатки:
- это отход от Vulkan-направления проекта;
- меньше явного контроля над GPU synchronization/resource lifetime;
- придётся заново проверить HDR path и поведение драйвера.

**Оценка:** полезный диагностический fallback для сравнения шейдеров, но не основной renderer.

## 3. Выбранная базовая архитектура

### Решение

**C++20 + CMake + Xlib/XRandR/XInput2 + Vulkan 1.2 + VMA + glslangValidator.**

Почему Vulkan 1.2: достаточен для требуемого рендеринга и позволяет не делать Vulkan 1.3 dynamic rendering обязательным условием запуска. Для первого renderer использовать обычные VkRenderPass/VkFramebuffer. Это более консервативный путь, чем вводить дополнительные optional feature requirements.

VMA использовать как единственную основную Vulkan helper library. Она снимает рутинную часть device memory allocation, но не скрывает Vulkan image layouts, descriptors или synchronization. Не добавлять vk-bootstrap, Volk, Vulkan-Hpp и render graph на старте: сначала проверить, что их реальная польза оправдывает ещё один слой.

### Зависимости

| Компонент | Статус | Назначение |
|---|---|---|
| Vulkan loader + headers | Обязательно | GPU API |
| Xlib | Обязательно | X11 display, window, events |
| XRandR | Обязательно | Выбор монитора и его геометрия |
| XInput2 / libXi | Обязательно для global click pulse | Raw button events без перехвата ввода |
| VMA 3.3.x | Включить, pin конкретную версию | GPU memory allocation |
| glslangValidator | Только build-time | GLSL → SPIR-V |
| spirv-val | Build/test-time | Проверка SPIR-V |
| CMake + Ninja | Build-time | Сборка |
| Sokol / SDL3 | Не включать | Не нужны для выбранного X11 пути |
| Slang | Не включать | Runtime compilation не требуется |
| QuickJS / cJSON / LZ4 | Не включать | Нет script VM, generic JSON или PKG |
| FFmpeg / VA-API / DRM | Не включать | Нет видео и direct scanout |
| miniaudio / PulseAudio / PipeWire API | Не включать | Звука нет |

Системные библиотеки X11 и Vulkan всё равно потребуются на целевой машине. Установка приложения не может заменить Vulkan loader и GPU driver. Для конечного пользователя в будущем можно собрать .deb; AppImage оценить отдельно из-за особенностей доступа к host Vulkan driver и X11.

### Предлагаемая структура исходников

    src/
      app/
        main.cpp
        app.cpp
        app.h
        options.cpp
      platform/x11/
        x11_platform.cpp
        x11_platform.h
        monitor.cpp
        ewmh.cpp
        input.cpp
      renderer/vulkan/
        vulkan_instance.cpp
        vulkan_device.cpp
        swapchain.cpp
        render_targets.cpp
        pipelines.cpp
        frame_renderer.cpp
      scene/
        gargantua_state.cpp
        gargantua_state.h
        gargantua_uniforms.h
      core/
        log.cpp
        clock.cpp
    shaders/
      source/
      generated/
    tests/
      scene_state_tests.cpp
    third_party/
      VulkanMemoryAllocator/

Структура предварительная: не создавать пустые файлы заранее. Добавлять модуль, когда у него есть конкретная ответственность.

## 4. Оконная система и взаимодействие с рабочим столом

### Окно

Использовать Xlib напрямую. Создавать окно на выбранном RandR output и до map задавать EWMH hints:

- _NET_WM_WINDOW_TYPE_DESKTOP;
- _NET_WM_STATE_BELOW;
- _NET_WM_STATE_STICKY;
- _NET_WM_STATE_SKIP_TASKBAR;
- _NET_WM_STATE_SKIP_PAGER.

Нужно проверить поведение именно на Cinnamon: EWMH hints являются соглашением с window manager, а не гарантией, что любое DE разместит окно идентично.

Одна копия приложения обслуживает один output. По умолчанию выбирать primary output; CLI --output HDMI-A-0 позволяет явно выбрать монитор. Не делать multi-monitor renderer до проверки первой версии.

### Курсор и клик

- Положение курсора опрашивать через XQueryPointer и переводить в координаты выбранного output.
- Сглаживание и преобразование координат выполнять в SceneState.
- Для глобального click pulse использовать XInput2 XI_RawButtonPress, выбранный на root window. Raw events не требуют grab и не должны перехватывать клики.
- Если XInput2 недоступен, приложение продолжает работать с параллаксом, а click pulse отключается с предупреждением. Не использовать глобальный pointer grab.

### Пауза при максимизированном окне

Сохраняем согласованное ранее поведение: пауза при активном окне, у которого одновременно присутствуют _NET_WM_STATE_MAXIMIZED_HORZ и _NET_WM_STATE_MAXIMIZED_VERT. Не заменять это проверкой _NET_WM_STATE_FULLSCREEN: fullscreen и maximized — разные состояния.

Проверять active window через _NET_ACTIVE_WINDOW, затем читать его _NET_WM_STATE. Опрос можно делать с небольшой частотой (например, 4 раза/сек), а не каждый кадр. При паузе прекращать GPU submissions и ожидать событий/следующей проверки; при возобновлении сбрасывать dt, чтобы не было скачка phase.

## 5. Vulkan renderer

### GPU и surface

1. Создать Vulkan instance с VK_KHR_surface и VK_KHR_xlib_surface.
2. Создать Xlib surface через vkCreateXlibSurfaceKHR.
3. Выбрать physical device, у которого есть graphics queue и present support для именно этой surface.
4. Выбрать queue family и создать logical device с VK_KHR_swapchain.
5. Проверить format features для RGBA16F: color attachment + sampled image.
6. Получить surface capabilities, formats и present modes, создать swapchain.

Не выбирать GPU только по названию или максимальной мощности. Критерий — совместимость graphics/present queue и необходимые форматы. Логировать выбранный GPU, driver, Vulkan API version и форматы.

### Два прохода

    X11 / Vulkan swapchain
              |
              v
      Pass 1: Raymarch
      target = output * 0.55
      format = RGBA16F
              |
              v
      Pass 2: Post
      input = raymarch target
      output = swapchain image
              |
              v
           Present

Для 1920×1080 raymarch target равен 1056×594. Округление размера должно быть детерминированным и не давать нулевые размеры на маленьких окнах.

Создавать по одному offscreen target на frame-in-flight. Один общий target при двух кадрах в полёте может быть перезаписан следующим кадром, пока предыдущий post pass ещё его читает. Альтернатива — один кадр в полёте, но она снижает CPU/GPU overlap. Рекомендуется два набора frame resources.

### HDR и вывод

- Первый target — VK_FORMAT_R16G16B16A16_SFLOAT, если поддерживаются color attachment и sampled image usage.
- Если формат недоступен, проверить VK_FORMAT_R32G32B32A32_SFLOAT. Не переходить молча на RGBA8: это теряет значения выше 1 до post-process.
- Post shader уже выполняет tone mapping и gamma encoding (pow(..., 1/2.2)). Поэтому предпочтителен swapchain UNORM format с подходящим nonlinear color space; нельзя автоматически выбирать SRGB format и получить двойное gamma conversion.
- Проверить все доступные surface formats. Если доступен только SRGB attachment, изменить output conversion осознанно и сравнить screenshot.

### Synchronization и ресурсы

Для первой версии:

- два frames-in-flight;
- command pool/buffer, fence и acquire/render semaphores на frame;
- image-in-flight fence tracking для swapchain images;
- отдельный raymarch target на frame slot;
- descriptor set для raymarch UBO и descriptor set для post UBO + sampled image;
- переход offscreen target из color attachment в shader read;
- переход swapchain image в color attachment и затем в present layout через render pass/layout transitions.

На resize: остановить использование старых swapchain resources, дождаться GPU, пересоздать swapchain-dependent targets/framebuffers/descriptors. Не пересоздавать Vulkan instance/device при обычном resize.

В debug build включать Khronos validation layer, если он установлен. Ошибки validation — блокирующие для соответствующего этапа.

## 6. Перенос GLSL и uniform-ов

Исходные шейдеры написаны в legacy GLSL стиле:

- attribute, varying;
- texture2D;
- gl_FragColor;
- отдельные uniform variables без Vulkan descriptor layout.

Для Vulkan нужны явные vertex input locations, varying locations, fragment output, descriptor set/binding и uniform block layout.

Не делать глобальный regex-rewrite всех файлов. У нас только четыре stage-файла, поэтому лучше один раз явно перевести их на Vulkan GLSL 450, сохранив математику raymarch/post без изменений.

Предлагаемая схема:
- set 0, binding 0: uniform buffer текущего pass;
- set 0, binding 1: combined image sampler только у post pass;
- vertex input: position и UV;
- fragment output: location 0.

Uniform buffer layout должен иметь проверяемое соответствие C++/GLSL: std140, alignas(16), offsetof static_assert или упакованные vec4-группы. Не полагаться на случайное совпадение glm::vec3 и std140.

Компиляция только при сборке:
- glslangValidator -V --target-env vulkan1.2;
- spirv-val --target-env vulkan1.2;
- SPIR-V binaries в build directory, не обязательны как исходные файлы в Git.

### Важная тонкость uRes

Исходный SceneScript задаёт uRes = output_size * 0.55 на effect. И raymarch, и post shaders используют uRes не только для aspect ratio, но и для частоты некоторых screen-space деталей. Не менять это поведение на uRes = текущий framebuffer size автоматически. Сначала сохранить source values, затем отдельно проверить, должны ли uniforms отличаться между pass-ами.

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

- Не переносить универсальный WallpaperManager, generic frame loop или effect graph.
- Не добавлять sound/audio subsystem.
- Не вводить абстракции для несуществующих типов слоёв.
- Не начинать с GUI или settings editor.
- Не добавлять Wayland, Windows, macOS до готового X11 renderer.
- Не оптимизировать шейдер до воспроизводимого эталона и GPU timing.
- Не заменять Vulkan на OpenGL ради более короткого первого прототипа без согласования.
- Не копировать код upstream без проверки GPL-3.0 и сохранения лицензий.
- Не менять алгоритм шейдеров одновременно с переносом API: сначала port, потом отдельные visual changes.

## 12. Технические источники

См. REFERENCE_INDEX.md. Важные первичные источники — Vulkan Specification/Guide, Khronos glslang и SPIR-V tools, AMD VMA, Xlib/XInput2, EWMH, XRandR, Sokol и SDL3 (для сравнения вариантов).
