> **Исторический документ.** Этот анализ описывает исходную импортированную сцену и upstream runtime. По решению от 2026-11-29 звук полностью исключён из целевого приложения: аудиослой, WAV, аудиозависимости и планы на аудиоподдержку удалены. Актуальная архитектура, решения и план разработки находятся в [DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md). При расхождениях приоритет у нового плана.

# Архитектурное исследование linux-wallpaperengine

Дата проверки: 2026-11-29  
Исследованный upstream: AzPepoze/linux-wallpaperengine, snapshot commit  
dbc43d6447609a8845817fe0d5fb5bc473bee625

Цель документа — выделить из универсального Wallpaper Engine runtime минимальные идеи и подсистемы, полезные для отдельного renderer GARGANTUA-Δ9. Это исследование, а не утверждённая спецификация реализации. Код движка в этот репозиторий пока не переносился.

## 1. Что фактически нужно воспроизвести

Текущая сцена в каталоге scene содержит:

- один image object размером 1920×1080, использующий render-source.png как исходную текстуру;
- один effect с двумя последовательными проходами;
- один звуковой слой с sounds/gargantua-ambient.wav в режиме loop;
- SceneScript, который управляет фазой, камерой, uniform-ами эффекта, click pulse и громкостью звука.

Граф проходов описан в scene/effects/singularity/effect.json:

1. Материал raymarch рисует в именованную цель _rt_SingularityBH.
2. Материал post читает _rt_SingularityBH в texture slot 0 и формирует итоговый кадр.

FBO объявлен с scale=1 и format=rgba_backbuffer. В upstream-коде, рассмотренном ниже, scale используется, а format из этого описания при создании именованной цели не применяется: Effect читает имя и scale, а ImageLayer::EffectTarget::create задаёт SG_PIXELFORMAT_RGBA8 напрямую. Поэтому нельзя считать, что одно только значение rgba_backbuffer гарантирует HDR-формат в upstream runtime.

Исходный render-source.png в документации сцены описывался как чёрная заглушка. Raymarch fragment shader не читает g_Texture0: его изображение строится процедурно. Post shader читает только g_Texture0, то есть результат первого прохода. Тем не менее удалять заглушку из runtime до проверки итогового результата не следует: сначала нужно подтвердить, что vertex/pipeline path не использует её косвенно.

## 2. SceneScript: что можно заменить нативным кодом

Логика скрипта в scene/scene.json не требует QuickJS как платформы. Её функции ограничены:

- чтение четырёх свойств: parallax, speed, glow, sound;
- обновление phase по dt и speed;
- сглаживание координат курсора;
- расчёт положения камеры;
- формирование импульса после клика с длительностью 1.6 секунды;
- расчёт и передача набора uniform-ов двум проходам;
- включение/выключение громкости звукового слоя.

Эту логику можно перенести в один C++ объект состояния сцены. Это не означает, что следует механически копировать SceneScript API или QuickJS bindings.

Особенности исходного скрипта, которые важно сохранить при переносе:

- dt ограничивается диапазоном 0.0001–0.05 секунды;
- курсор переводится в нормализованные координаты [-1, 1] и сглаживается через коэффициент 1-exp(-dt*5);
- phase увеличивается на dt*speed/16 и циклически ограничивается единицей;
- camera azimuth/elevation сглаживаются отдельно;
- click pulse затухает на протяжении 1.6 секунды;
- OUTPUT_SCALE равен 0.55; скрипт передаёт uRes как размер desktop output, умноженный на этот коэффициент;
- звуковой слой получает громкость 0.5 или 0.0.

Важно не смешивать uniform uRes с реальным размером Vulkan render target. В скрипте uRes — значение шейдера. Фактический размер изображения определяется созданной GPU-целью. Новый renderer должен явно задавать оба параметра и не предполагать, что изменение uniform автоматически уменьшает render target.

## 3. Жизненный цикл приложения в upstream

Основные точки входа:

- src/app/main.cpp — разбирает CLI, выбирает GPU, находит Wallpaper Engine assets, инициализирует аудио и Sokol, загружает wallpaper и регистрирует frame/event/cleanup callbacks.
- src/app/frame_loop.cpp — выполняет обновление сцены, input, audio, scripts и rendering.
- src/shared/graphics/backend/surface.h и surface.cpp — дают renderer-у интерфейс к размеру поверхности, frame time, Vulkan environment и swapchain.

В обычном оконном режиме upstream использует Sokol App. В initGraphics создаётся Sokol GFX через sg_setup с environment, полученным из surface::environment(). В frame callback вызывается runFrame, а в конце кадра — sg_commit.

SurfaceProvider — полезная архитектурная идея: renderer не обязан знать, кто владеет окном и swapchain. Upstream использует этот интерфейс, в частности, для собственного Wayland layer-shell backend. Для первой X11-версии нашего проекта отдельный универсальный интерфейс поверхности не обязателен, но границу между platform/window и renderer лучше сохранить.

### X11 desktop window

В upstream X11 desktop mode не создаёт отдельный тип X11 surface. Sokol создаёт обычное окно, после чего x11 plugin:

- ищет окно по title;
- получает геометрию монитора через XRandR;
- задаёт _NET_WM_WINDOW_TYPE_DESKTOP;
- задаёт состояния BELOW, STICKY, SKIP_TASKBAR и SKIP_PAGER;
- временно unmапит окно, перемещает и изменяет размер, затем мапит снова.

Отдельно XQueryPointer получает глобальные координаты курсора и переводит их в нормализованные координаты выбранного монитора. Эта функция возвращает положение, но не глобальные события нажатия кнопок. В upstream click/button state поступает через события Sokol App, то есть только когда событие доставлено самому wallpaper window. Поэтому click pulse в нашей сцене будет срабатывать при клике по видимой области рабочего стола, но не автоматически при клике по любому окну поверх обоев. Если понадобится глобальный click trigger, это отдельная XInput2-задача; её нельзя считать уже реализованной upstream.

Проверенный X11 helper также не отслеживает состояние активного окна и не реализует pause при maximized/fullscreen приложениях. Это отдельная политика энергосбережения, которую не нужно смешивать с базовым renderer lifecycle.

Для нашего X11-режима это достаточно компактная основа. Нужно учитывать, что это EWMH desktop window, а не compositor layer-shell surface. Wayland-поддержку не требуется включать в первую версию.

Upstream-файлы:
- app/main.cpp
- app/platform/x11_desktop/x11_desktop.cpp
- shared/graphics/backend/surface.h
- app/platform/wayland_layer/layer_app.cpp

## 4. Что делает универсальный frame loop

В upstream updateFrame объединяет много независимых подсистем:

1. обновляет viewport;
2. получает глобальное положение курсора;
3. переводит координаты курсора в пространство сцены;
4. обновляет pointer state для шейдеров;
5. обновляет время и frametime;
6. обновляет AudioEngine и аудиоспектр;
7. запускает SceneScript;
8. обслуживает media thumbnail bridge;
9. обновляет video textures;
10. обновляет camera parallax;
11. обновляет все scene layers.

После этого runFrame обслуживает переключение wallpaper, transition compositor, offscreen composition, swapchain pass, отладочную визуализацию и commit.

Для GARGANTUA-Δ9 не нужны пункты, связанные с media, видео, универсальными слоями, переходами между wallpaper и debug UI. Минимальный цикл может состоять из:

1. обработать X11 events и получить текущее состояние указателя;
2. вычислить dt и обновить native scene state;
3. обновить uniform buffers;
4. выполнить raymarch pass в низком разрешении;
5. выполнить post pass в разрешении вывода;
6. представить кадр;
7. при необходимости обновить/проверить looped audio.

## 5. Effect chain и реальный размер render target

Ключевые upstream-файлы:

- wallpaper/2d/layers/image/image_layer_effects.cpp
- wallpaper/2d/layers/image/image_layer_effect_chain.cpp
- wallpaper/2d/layers/image/image_layer.h
- wallpaper/2d/effects/effect.cpp

Универсальная цепочка эффектов сложнее, чем два последовательных fullscreen draw:

- поддерживает несколько эффектов и pass-ов;
- хранит ping-pong buffers;
- поддерживает именованные render targets;
- разрешает ссылки на предыдущий результат и другие render targets;
- отслеживает aliasing input/output, чтобы не читать и писать одну Vulkan image одновременно;
- умеет пропускать статичные цепочки, если их inputs и uniforms не изменились;
- поддерживает crop, named target scale и дополнительные texture bindings.

Для фиксированной сцены достаточно двух заранее известных ресурсов и двух проходов. Универсальный граф, динамические имена FBO и ping-pong pool можно не переносить.

### Важные детали downscale

В upstream ensureEffectTargets сначала решает, разрешено ли уменьшать общий effect target. Уменьшение блокируется, если слой fullscreen/copy-background/compose-region, если pass pixel-exact, если pass читает composite target или имеет уже привязанный texture0. Если уменьшение разрешено, размер рассчитывается через resolution settings и физический размер слоя.

Именованная цель затем создаётся относительно effect_target_width/height с учётом render_scale из FBO. В нашем effect.json scale=1, то есть именованная цель не вводит дополнительного уменьшения сама по себе.

В текущих перенесённых scene/shaders/singularity/raymarch.frag и post.frag нет gl_FragCoord, dFdx, dFdy или fwidth. Следовательно, утверждение, что именно производные dFdx/dFdy делают этот конкретный raymarch pass pixel-exact, для текущей версии файлов неверно. В upstream helper такие токены действительно переводят shader в pixel-exact режим, но проверенный raymarch shader их не содержит.

Практический вывод: для нового renderer не нужно воспроизводить сложную систему eligibility. Размеры задаются напрямую:
- raymarch target: output_width*0.55 на output_height*0.55;
- post output: полный размер swapchain.

Значения uRes при этом нужно передавать согласно поведению исходного скрипта, а не выводить автоматически из текущего framebuffer.

### HDR target

В raymarch.frag накопленный цвет может выходить за диапазон 0..1. Post.frag выполняет последующую обработку, включая тональную компрессию и gamma conversion. Если между проходами использовать RGBA8, значения выше 1 будут потеряны до post-processing.

В upstream ImageLayer::EffectTarget::create задан RGBA8, а формат из FBO JSON не используется в показанном пути создания именованных targets. Для нового renderer разумно предусмотреть RGBA16F для промежуточного raymarch target и отдельно проверить точность итогового изображения. Формат swapchain при этом определяется его реальными возможностями и не должен автоматически считаться HDR.

## 6. Shader pipeline upstream

Универсальная подготовка шейдера состоит из нескольких этапов:

1. ShaderPass читает vertex и fragment source через asset resolver.
2. ShaderSourceProcessor раскрывает include и исправляет ряд различий между GLSL dialects.
3. Удаляется исходный #version; attribute/varying переводятся в in/out; gl_FragColor/gl_FragData переводятся в выходную переменную.
4. ShaderPass извлекает объявления uniform-ов и строит данные material properties.
5. ShaderCompiler описывает uniform blocks, sampler slots, vertex attributes и pipeline state для Sokol.
6. shader_backend подготавливает Vulkan bindings, преобразует GLSL в Vulkan-совместимый source и передаёт его Slang.
7. Slang компилирует vertex/fragment stages в SPIR-V; результат кешируется в памяти и на диске.
8. Sokol создаёт shader и pipeline из SPIR-V.

Slang здесь не просто внешний компилятор: upstream backend также адаптирует GLSL и descriptor bindings под Sokol/Vulkan. Поэтому нельзя удалить Slang из xmake и ожидать, что произвольный SPIR-V автоматически подойдёт к существующему ShaderCompiler.

Для фиксированных двух шейдеров универсальная обработка не нужна. Возможны два пути:

- оставить Sokol GFX, но заранее собирать и поставлять SPIR-V, используя заранее известные uniform blocks и texture slots;
- использовать прямой Vulkan и явно описать descriptor set layouts, pipeline layouts и uniform buffers.

Первый путь сохраняет значительную часть уже знакомой Sokol-инфраструктуры. Второй даёт больше контроля над Vulkan и HDR, но требует самостоятельно реализовать больше кода. Выбор пока не сделан. Перед выбором нужно проверить на небольшом прототипе оба прохода, uniform layout, sampler binding и RGBA16F target.

Текущие scene shaders используют legacy GLSL constructs: varying, texture2D и gl_FragColor. Для build-time SPIR-V pipeline понадобится либо ограниченный и проверяемый source conversion, либо перевод этих четырёх stage-файлов на явно заданный Vulkan GLSL dialect. Переписывать алгоритм raymarch/post не требуется.

Upstream-файлы:
- shared/graphics/shader/shader_processor.cpp
- shared/graphics/shader/shader_slang_compile.cpp
- shared/graphics/shader/shader_backend.cpp
- shared/graphics/shader/shader_compiler.cpp
- shared/graphics/passes/shader_pass.cpp

## 7. Audio

Upstream AudioEngine построен на miniaudio и поддерживает playback, capture, spectrum analysis, groups, streams, volume fading и разные типы звуковых источников.

Наша сцена использует только один WAV, loop playback и изменение громкости. Нужна только небольшая часть miniaudio:
- открыть playback engine;
- загрузить WAV;
- включить looping;
- менять volume между 0 и 0.5;
- корректно остановить и освободить звук при завершении.

Не нужны audio monitor capture, spectrum FFT, PCM streams, video audio, sound groups и crossfade между wallpaper. QuickJS и универсальный SoundLayer также не нужны.

## 8. Зависимости: предварительная классификация

Список получен из xmake.lua и связанного исходного кода upstream. Это не готовый список пакетов для удаления: часть системных библиотек может требоваться Sokol App backend.

| Зависимость / подсистема | Решение для GARGANTUA-Δ9 | Причина |
|---|---|---|
| Vulkan loader + GPU driver | Оставить | Рендеринг |
| Vulkan headers | Оставить на этапе сборки | Vulkan API declarations |
| Sokol | Вероятно оставить для первого варианта | Window/app lifecycle и GFX abstraction |
| X11 | Оставить | X11 window, events, pointer |
| XRandR | Оставить, если выбираем monitor по имени | Monitor geometry |
| Xcursor / Xi | Проверить вместе с Sokol X11 backend | Могут быть нужны его платформенной части |
| miniaudio | Оставить | Loop playback WAV |
| Slang runtime | Кандидат на удаление | Два фиксированных shader pair можно компилировать при сборке |
| LZ4 | Удалить | PKG/VFS не нужен в runtime |
| cJSON | Удалить или оставить только для будущих настроек | Универсальный scene/effect parser не нужен |
| QuickJS | Удалить | SceneScript заменить C++ кодом |
| stb | Вероятно удалить | Нет необходимости декодировать generic image assets после подтверждения роли placeholder |
| FFmpeg и VA-API | Удалить | Нет video layers |
| libdrm | Удалить, если не нужен GPU probe | Не требуется простому Vulkan render loop |
| Qt6 WebEngine | Не включать | Нет web wallpaper |
| Wayland layer-shell | Не включать в первой версии | Целевая первая платформа — X11 |
| MPRIS / systemd | Не включать | Сцена не читает информацию о media session |
| ImGui | Только опционально для dev build | Не нужен runtime wallpaper |
| linmath.h | Под вопросом | Для fullscreen quad и небольшой камеры можно обойтись минимальной math-структурой |

В upstream xmake также напрямую линкует slang-compiler, slang-rt, Vulkan, X11/Xcursor/Xi, FFmpeg-компоненты, VA/DRM, dl, m и pthread. Удалять системные библиотеки нужно после проверки реальных linker dependencies выбранного Sokol/backend варианта, а не только по смыслу scene features.

## 9. Предлагаемая граница нового runtime

Предлагаемая логическая структура, без фиксации конкретных файлов:

- PlatformX11: окно, X11 event pump, монитор, EWMH desktop state, cursor position.
- Renderer: Vulkan/Sokol device, swapchain, pipeline и ресурсы.
- SceneState: phase, camera, pointer smoothing, click pulse, свойства пользователя.
- SceneRenderer: raymarch target, post pass, uniform updates.
- Audio: один looped WAV.
- App: lifecycle, frame pacing, logging, cleanup.

В runtime не требуется загружать scene.json, effect.json и material JSON. Они остаются источником данных и документацией. Значения можно перенести в типизированные C++ структуры, а исходные JSON-файлы оставить в репозитории как reference assets.

## 10. Что ещё нужно проверить до реализации

1. Сравнить картинку и поведение текущей сцены с исходным браузерным/Wallpaper Engine результатом, особенно после реального downscale 0.55.
2. Проверить, нужен ли render-source.png для vertex input/pipeline или он полностью заменяется fullscreen triangle.
3. Проверить цветовой диапазон raymarch output и выбрать RGBA16F intermediate target.
4. Выбрать Sokol GFX + precompiled SPIR-V или прямой Vulkan на минимальном прототипе.
5. Проверить X11 desktop window lifecycle на Cinnamon: правильный output, позиция, размер, BELOW/STICKY/SKIP_TASKBAR/SKIP_PAGER.
6. Отдельно решить pause/resume policy. Не следует автоматически считать fullscreen и maximized одним и тем же состоянием окна.
7. Проверить корректное завершение приложения и audio playback при выходе из desktop session.

До завершения этих проверок не следует переносить большие части upstream source tree. Самая ценная часть исследования — не файлы универсального движка, а точное описание двух render passes, window/swapchain boundary и небольшого native scene update loop.

## 11. Основные upstream source files

Все ссылки закреплены за исследованным commit:

- [main.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/app/main.cpp)
- [frame_loop.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/app/frame_loop.cpp)
- [x11_desktop.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/app/platform/x11_desktop/x11_desktop.cpp)
- [surface.h](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/backend/surface.h)
- [image_layer_effects.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/wallpaper/2d/layers/image/image_layer_effects.cpp)
- [image_layer_effect_chain.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/wallpaper/2d/layers/image/image_layer_effect_chain.cpp)
- [image_layer.h](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/wallpaper/2d/layers/image/image_layer.h)
- [effect.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/wallpaper/2d/effects/effect.cpp)
- [shader_processor.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_processor.cpp)
- [shader_slang_compile.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_slang_compile.cpp)
- [shader_backend.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_backend.cpp)
- [shader_compiler.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/graphics/shader/shader_compiler.cpp)
- [audio_engine.cpp](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/src/shared/audio/audio_engine.cpp)
- [xmake.lua](https://github.com/AzPepoze/linux-wallpaperengine/blob/dbc43d6447609a8845817fe0d5fb5bc473bee625/xmake.lua)

