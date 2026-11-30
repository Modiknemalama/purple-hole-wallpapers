# Native runtime source map — GARGANTUA-Δ9

> For the authoritative app/scene/X11/Vulkan/Sokol/Slang dependency split and migration order, see [NATIVE_BACKEND_MIGRATION_MAP.md](NATIVE_BACKEND_MIGRATION_MAP.md). This earlier map is retained as a concise source index.

Статус: карта составлена по закреплённому upstream snapshot и удалённым scene/analytic assets. Она не заменяет проверку точного локального merge-коммита интеграционной ветки.

## Источники и границы достоверности

- Закреплённый upstream: AzPepoze/linux-wallpaperengine, commit dbc43d6447609a8845817fe0d5fb5bc473bee625. GitHub API подтверждает commit и рекурсивное дерево из 555 записей; в нём присутствуют C++ исходники src/, xmake.lua, tests, utils и third_party.
- Пользователь подтвердил, что upstream был импортирован в ~/src/purple-hole-wallpapers в ветку integration/upstream-azpepoze-dbc43d6; первоначальный import добавил 497 файлов, включая src/app/main.cpp и xmake.lua.
- Пользователь сообщает о последующем локальном merge 58efff8 — Merge analytic lensing and disk thickness prototype. Это короткий префикс, не независимо подтверждённый hash. Полный hash, точный HEAD и изменения после него нужно считать неподтверждёнными до чтения локальной ветки.
- ~/src/linux-wallpaperengine — отдельный checkout. Не считать его текущим содержимым ~/src/purple-hole-wallpapers и не брать из него изменения автоматически.
- Шесть текущих remote branches репозитория не содержат imported C++ tree. Это ограничение remote view, а не свидетельство отсутствия source tree в пользовательском локальном проекте.

## Существующий runtime и границы перехода

| Подсистема | Реальные файлы pinned upstream | Наблюдаемое состояние и решение |
|---|---|---|
| Application entry/lifecycle | src/app/main.cpp | Содержит init/frame/event/cleanup и CLI, но использует sokol_main, sapp_desc, Sokol callbacks и sg_setup. Сохранить подходящую CLI/init-логику; lifecycle/window bootstrap перевести на собственный Xlib + Vulkan. |
| Frame/update loop | src/app/frame_loop.cpp, src/app/frame_loop.h | Содержит update, scene tick, input, timing и frame orchestration. Рендер-половина вызывает sg_begin_pass, sg_end_pass, sg_commit и Sokol swapchain. Сохранить нужную fixed-scene update/input часть; submission/presentation заменить Vulkan frame loop. |
| X11/XRandR | src/app/platform/x11_desktop/x11_desktop.cpp, x11_desktop_loader.cpp, x11_desktop.h | Реальный Xlib/XRandR код: XOpenDisplay, XRRGetMonitors, pointer query, EWMH desktop properties. Сейчас это plugin, который ищет уже созданное Sokol окно по title. Полезны output/pointer/EWMH операции; создание окна/event loop и привязку к VkSurfaceKHR нужно адаптировать к собственному Xlib window. |
| Vulkan discovery | src/shared/graphics/backend/gpu_device_manager.cpp, .h | Уже использует Vulkan 1.2 API и перечисляет physical devices, PCI/UUID и DRM node. Создаёт отдельный VkInstance, но не создаёт VkDevice, queues, Xlib surface, swapchain или renderer resources. Использовать как reference/кандидат для GPU selection; не считать готовым owner Vulkan context и не создавать второй независимый instance в target renderer. |
| Sokol surface adapter | src/shared/graphics/backend/surface.cpp, .h | SurfaceProvider возвращает Sokol sg_environment/sg_swapchain; fallback использует sapp_*/sglue_*. Заменить реальными Xlib extent, VkSurfaceKHR, swapchain и acquire/present. |
| Generic renderer | src/shared/graphics/render.h, render_init.cpp, render.cpp, pipeline_variants.*, gfx_resource.h | renderer_t хранит Sokol pipeline/buffer/image/view/sampler handles; init создаёт геометрию, samplers, fallback images и pipelines через sg_make_*. Это не native Vulkan layer. Для одной фиксированной сцены не портировать весь sprite/mesh/effect framework автоматически; выделить нужные fullscreen Scene Render и Post passes. |
| Shader/effect runtime | src/shared/graphics/passes/*, src/shared/graphics/shader/*, включая shader_pass.*, shader_compiler.cpp, shader_backend.cpp, shader_vulkan_source.cpp | Материалы/эффекты готовятся динамически, Sokol sg_shader_desc/sg_* управляют pipelines, GLSL-подобный исходник преобразуется и компилируется через Slang во время выполнения. Целевой путь — узкий build-time GLSL 450 → SPIR-V, явные descriptor bindings, без Slang runtime и generic material compiler. |
| Scene runtime | src/wallpaper/2d/scene_2d_wallpaper.*, scene_2d.*, scene_builder.*, layers/*, script/* | Полноценный универсальный 2D wallpaper/layer/SceneScript runtime. Не удалять до трассировки поведения сцены. Для одной фиксированной GARGANTUA сцены вероятнее нужен компактный C++ SceneState/camera/time/input path; полезную математику переносить выборочно, не тащить весь layer/plugin stack автоматически. |
| Asset loading | src/shared/assets/asset_manager.*, providers/*, tex_decoder.*, texture_decode_cache.*, src/shared/core/vfs.* | Есть providers, VFS, decoders/cache, но AssetManager тесно связан с Sokol GfxImage/sg_image, video и audio. Текущие удалённые scene assets — JSON/material/shader и preview/reference images. Сначала определить runtime assets точной локальной сцены. Для LUT нужен отдельный byte-level CPU reader, не Sokol image path. |
| Build | xmake.lua | Уже настроен C++20, но linux-wallpaperengine собирает широкие source globs и тянет Sokol, Slang, miniaudio, QuickJS, video/VA-API, X11/Xi и другие engine dependencies. Оставить xmake, затем перейти к явным target sources и удалять зависимости только после callsite/dependency audit. |

## Scene/LUT файлы, уже присутствующие в аналитической ветке

- scene/shaders/singularity/raymarch.frag и .vert — legacy scene shader/reference. Старую volumetric disk raymarch ветку не включать обратно.
- scene/shaders/singularity/post.frag и .vert — исходная post-processing стадия; целевой архитектурой остаётся отдельный pass.
- scene/shaders/singularity/analytic_disk.glsl — helper include с impact parameter, broken ray, annulus/Gaussian quadrature, LUT lookup и transfer primitives. Сам по себе не является fragment entry point.
- tools/tests/shaders/analytic_disk_include_test.frag — только CI fixture; он не заменяет настоящий Scene Render entry point.
- scene/scene.json, scene/materials/singularity/*.json, scene/effects/singularity/effect.json — scene parameters и legacy configuration.

## Implementation sequence после получения точного integration tree

1. Проверить точный HEAD, merge ancestry, status и diff локальной integration ветки. Установить, какие изменения после pinned upstream и merge 58efff8 уже присутствуют; не повторять их и не затирать незакоммиченные правки.
2. Проследить действительных владельцев VkInstance, VkPhysicalDevice, VkDevice, graphics queue, command pool и swapchain в локальном состоянии. Upstream GpuDeviceManager не является готовым owner для этого.
3. Добавить CPU-only C++20 reader для GARG1DLT и GARG1DMT в существующую структуру проекта: explicit little-endian decoding; overflow-safe exact-size checks; version/metadata/domain/payload validation; malformed-file/roundtrip tests. Никаких Vulkan allocations до полного CPU validation.
4. Встроить LUT GPU ресурсы в фактический owner целевого Vulkan renderer: проверить VK_FORMAT_R32_SFLOAT и VK_FORMAT_R32G32B32A32_SFLOAT для 1D optimal images с sampled + transfer-destination usage и maxImageDimension1D; staging upload; views; descriptors; layout transitions; синхронизация и lifetime относительно frames in flight.
5. Создать настоящий Vulkan GLSL 450 Scene Render fragment entry point и подключить оба LUT. Сохранить отдельный HDR RGBA16F target и post pass. Один transmittance переносить через все nodes, annulus intervals и обе ноги broken ray.
6. Дополнить существующий CI: Python suite, C++ reader tests/malformed files, compile настоящего Scene Render и Post GLSL под Vulkan 1.2, spirv-val. Оставить helper fixture как unit-level check.
7. Только после реальной сборки и запуска native приложения, которое читает оба LUT и использует их в Scene Render, готовить локальную RX 5600 XT проверку.

## Безопасный доступ к локальной ветке

Нормальный путь — опубликовать существующую ветку новым remote ref обычным non-force push. Перед push проверить status и точный HEAD. Push отправит только committed history; незакоммиченные изменения останутся локально. Если push не подходит, альтернативой будет git bundle или архив точной integration revision.