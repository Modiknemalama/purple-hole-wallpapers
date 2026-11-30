# Промпт для продолжения разработки GARGANTUA-Δ9

Продолжи разработку проекта **Purple Hole Wallpapers / GARGANTUA-Δ9** с текущего состояния репозитория. Работай как инженер, который сначала изучает реальные исходники и Git-состояние, затем делает небольшие проверяемые изменения. Не начинай проект заново и не подменяй существующий код упрощённой демонстрацией.

## 1. Цель проекта и архитектурные решения

Нужна специализированная программа для одной сцены GARGANTUA-Δ9, а не универсальный движок запуска чужих wallpaper-сцен.

Целевая архитектура:

- C++20.
- Linux Mint / Cinnamon / X11.
- Прямой Vulkan 1.2 + Xlib/XRandR.
- XInput2 — только если останется глобальный click pulse.
- Два графических прохода: Scene Render записывает linear HDR в RGBA16F intermediate image; отдельный post-processing pass формирует конечный кадр.
- Sokol App/GFX не должен попасть в итоговый runtime.
- xmake пока сохраняется; GLSL 450 компилируется в SPIR-V на этапе сборки.
- Аудио не нужно и не планируется.
- Не добавляй generic scene graph, PKG/VFS, QuickJS, FFmpeg/video, Qt WebEngine, MPRIS, SDL/GLFW, VMA/vk-bootstrap/Volk/Vulkan-Hpp и прочие необязательные зависимости без конкретного обоснования.
- Сохраняй GPL-3.0 и third-party notices.

**Не объединяй целиком post-processing с Scene Render.** Пространственные эффекты glow, chromatic aberration и anamorphic streaks требуют выборки соседних/смещённых областей готового изображения. Селективную fusion локальных операций можно оценивать позже, отдельно и только с визуальным A/B и GPU timings.

## 2. Главное ограничение текущего состояния Git

Репозиторий: https://github.com/Modiknemalama/purple-hole-wallpapers

На момент последней синхронизации:

- PR #2: https://github.com/Modiknemalama/purple-hole-wallpapers/pull/2 — feat: calibrate analytic disk material and lensing math, head branch work/analytic-lensing-coordinate-fix, target work/analytic-lensing-disk-prototype, открыт и остаётся draft.
- PR #3: https://github.com/Modiknemalama/purple-hole-wallpapers/pull/3 — GitHub-first workflow documentation, branch docs/github-first-agent-workflow-prototype, открыт и остаётся draft.
- SHA текущего head PR #2 намеренно не закреплён в этом prompt, потому что последующие документационные коммиты меняют его. Получи актуальный head через GitHub перед любыми выводами или правками.
- Последняя подтверждённая проверка: GitHub Actions run #34, 46 Python-тестов прошли за 17.917 с, затем glslangValidator -V --target-env vulkan1.2 скомпилировал тестовый wrapper для analytic GLSL include, а spirv-val --target-env vulkan1.2 принял SPIR-V:
  https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46460343283
- После проверенного source/test commit da58599808fad23c9291ae4b60f3e7ff6d8d650f в PR #2 были добавлены только документационные изменения. Повторно проверь текущую историю и CI.
- PR #2 и #3 **не слиты**. Не сливай их автоматически и не меняй base branch без анализа.

Пользователь подтвердил, что локальная кодовая база ~/src/purple-hole-wallpapers уже содержит 497 импортированных файлов upstream C++20/xmake на ветке integration/upstream-azpepoze-dbc43d6. Первоначальный import merge — b2cc18f..., а последний известный пользовательский merge — 58efff8 (Merge analytic lensing and disk thickness prototype). Получи полный SHA/HEAD из точного локального checkout после безопасного доступа.

Шесть опубликованных GitHub branches не содержат imported src/ и xmake.lua, но это ограничение remote visibility, НЕ отсутствие C++ в проекте. ~/src/linux-wallpaperengine — отдельный checkout с пользовательскими диагностическими изменениями; не считай его копией.

См. docs/NATIVE_BACKEND_MIGRATION_MAP.md: он отделяет полезную app/scene/CPU asset инфраструктуру от заменяемого Sokol/Slang графического контура. Не импортируй upstream заново и не создавай параллельный renderer. Точный локальный merged tree и uncommitted changes ещё должны быть прочитаны до source edits.

## 3. Состояние аналитического lensing/disk прототипа

### Deflection LUT

- Legacy scene фиксирует uLens=0.9.
- По слабополевому соответствию эффективная масса: M_eff = uLens/2 = 0.45.
- Observer radius около 24 scene units.
- bCritical = 3*sqrt(3)*M_eff ≈ 2.338268590.
- Hybrid split: bSplit = 15*M_eff = 6.75.
- Табличный максимум около 24.460618882, немного ниже локального tangent impact.
- В LUT хранится полный угол отклонения как функция impact parameter, а не полная геодезическая траектория.
- Reference flat-space angle исправлен с учётом одинакового локального угла запуска статического наблюдателя.
- gargBuildBrokenRay() пока использует две прямые части и поворот на евклидовой точке ближайшего подхода. Это тонколинзовая аппроксимация, а не точная Schwarzschild geodesic.
- Если near/far-side lensing окажется недостаточным, исследуй 2D trajectory LUT. Не возвращай runtime volume raymarch для толщины диска.

### Smooth disk core

- Старый disk volume branch был намеренно отключён пользователем при uThick=0.01: прежний raymarch объёма давал артефакты.
- **Не включай старую volume ветку обратно.**
- Новая модель: radial LUT {K(r), S0.rgb(r)} плюс Gaussian vertical profile и аналитическая quadrature по двум прямым сегментам broken ray.
- CPU quadrature использует Gaussian-normalized vertical coordinate, ordered nodes и effective weights.
- На текущем конечном корпусе из 21 значимого camera-like ray максимум ошибки около 0.229%, максимум 45 наблюдавшихся узлов. Это не доказательство глобальной верхней границы.
- Высокочастотные pnoise/pfbm не интегрируются этой низкозатратной core quadrature (типичная показательная ошибка около 2.46%). Держи эти детали как отдельные overlays либо исследуй band-limited representation.
- Base smooth core отдельно от cyan swirl^5, arcs, hologram sweep, glitch chroma и meteors. Не дублируй overlays внутри extinction/source LUT.

### Directional material correction / transfer

- Legacy base source correction:
  beamF(toward) * diskTint(r,toward) / diskTint(r,0).
- Она меняет source radiance S0 only, а не extinction K и не optical depth.
- CPU code валидирует toward ∈ [-1,1], конечные RGB/parameters и tint denominator; toward=0 возвращает исходный source точно.
- В GLSL include добавлены:
  - gargApplyDirectionalDiskSource()
  - gargAccumulateDiskSegment()
  - gargSampleDiskMaterialLut()
  - geometry, annulus, deflection и Gaussian helpers.
- Front-to-back transfer должен переносить один и тот же T через все quadrature nodes, annulus intervals и обе ноги broken ray:
  L += T*S*(1-exp(-delta_tau)); T *= exp(-delta_tau).
- Не сбрасывай T на второй ноге или между интервалами.

## 4. LUT binary contract — уже реализованная часть

Файлы:

- tools/generate_deflection_lut.py
- tools/generate_disk_material_lut.py
- tools/lut_binary.py — строгие CPU readers для version-1 файлов.
- tools/tests/test_lut_binary.py — roundtrip и негативные проверки.
- docs/LUT_BINARY_FORMATS.md — точная спецификация смещений, типов, размеров, sample coordinate mapping и Vulkan upload contract.

Форматы:

**GARG1DLT v1**
- Magic 8 bytes.
- Header <8sII7d, 72 bytes.
- uint32 version, uint32 count, затем 7 float64: mass, observer_radius, b_critical, b_max, epsilon, b_split, low_fraction.
- Payload: count float32 углов в радианах.
- Default 2048 entries, 8264 bytes.

**GARG1DMT v1**
- Magic 8 bytes.
- Header <8sIIII8d, 88 bytes.
- uint32 version, count, angle_samples, phase_samples, затем 8 float64: seed, color_mix, rin, rout, height_base, height_slope, alpha_scale, max_alpha.
- Payload: RGBA float32 per radius: R=K, GBA=S0.rgb.
- Radius entries равномерно распределены от rin до rout включительно.
- Default 128 entries, 128 angles, 64 phases, 2136 bytes.

Строгий Python reader проверяет:
- magic/version;
- minimum count/sampling dimensions;
- ровно ожидаемый file size, rejects truncated/trailing data;
- finite metadata/payload;
- impact domain, radius and scale-height/alpha domains;
- nonnegative samples/extinction/source channels.

Предполагаемые Vulkan representation:
- deflection: 1D sampled image VK_FORMAT_R32_SFLOAT;
- disk material: 1D sampled image VK_FORMAT_R32G32B32A32_SFLOAT.
- Manual texelFetch interpolation, linear filtering не требуется.
- Query physical-device support for 1D optimal-tiled images with sampled + transfer-destination usage and check maxImageDimension1D.
- CPU validation до GPU allocation; upload только payload, не header.
- Сохраняй float32 в первом варианте. Не переходи на float16 без численной и visual A/B проверки.

**Ни C++ reader, ни Vulkan image upload пока не реализованы.**

## 5. Текущее CI

Workflow: .github/workflows/python-tests.yml.

- Python 3.11.
- python -m unittest discover -s tools/tests -p "test_*.py" -v.
- glslang-tools и spirv-tools.
- Компилирует tools/tests/shaders/analytic_disk_include_test.frag как Vulkan 1.2, включает scene/shaders/singularity/analytic_disk.glsl, затем запускает spirv-val.

Run #34:
- 46 Python tests — passed.
- GLSL wrapper compilation — passed.
- SPIR-V validation — passed.

Fixture проверяет include и отдельные helper callsites, но не настоящий native Scene Render entry point и не GPU execution.

## 6. Следующая работа — строгий порядок

1. Сначала заново проверь текущие PR #2/#3 heads, diff, CI и файлы на GitHub. Не полагайся на записанные выше SHA без проверки.
2. Убедись, что docs/LUT_BINARY_FORMATS.md, tools/lut_binary.py и тесты действительно присутствуют на актуальном head.
3. Посмотри, существует ли доступная на GitHub ветка с полным native C++ source. Не предполагай, что пользовательская integration branch опубликована.
4. Как только native source будет доступен, реализуй небольшой C++20 LUT reader в настоящем проекте:
   - строгое чтение двух форматов по docs/LUT_BINARY_FORMATS.md;
   - explicit little-endian decode без packed-struct reinterpret_cast;
   - точные размеры и проверки overflow до allocation;
   - валидация metadata/payload до Vulkan allocation;
   - тесты malformed files и roundtrip;
   - compile C++ tests in GitHub CI.
   Не добавляй внешнюю библиотеку для разбора этих двух маленьких форматов.
5. Интегрируй загрузку LUT в реальный native Vulkan renderer:
   - VK_FORMAT_R32_SFLOAT для deflection;
   - VK_FORMAT_R32G32B32A32_SFLOAT для material;
   - physical-device format/image support checks;
   - staging upload, 1D image/view, layout transition, sampler/descriptor;
   - one-time init load и правильный resource lifetime относительно in-flight frames.
6. Добавь настоящий Vulkan GLSL 450 Scene Render fragment entry point и подключи deflection/material LUT, geometry и transfer helpers. Сохраняй текущую двухпроходную архитектуру (Scene Render HDR → post), не включай старый volume raymarch.
7. Подключи analytic disk transfer на обеих ногах bent ray с единым T. Сначала используй mean radial profile без шумовых overlays; отдельно перенеси thin visual overlays после core A/B.
8. Добавь SPIR-V compile/validation для настоящего Scene Render stage в CI. Wrapper fixture оставь как быстрый unit-level guard.
9. Перед запросом локального GPU теста проверь всё, что возможно на GitHub/CI: Python, C++ reader tests, malformed-file tests, shader compilation, SPIR-V validation.
10. Только когда native app действительно собирается, запускается и читает LUT, переходи к локальной RX 5600 XT проверке. До этого не проси пользователя гонять GPU тесты.

## 7. Когда дойдёшь до RX 5600 XT — обязательная подготовка

Пользовательская машина по ранее предоставленным данным:
- Linux Mint, Cinnamon, X11.
- AMD Radeon RX 5600 XT / RADV / NAVI10.
- Ранее использовался output HDMI-A-0, 1920×1080.
- Ранее native log показывал effect/render extent 1056×594 при 60 FPS (scale 0.55). Это прежнее наблюдение, не доказательство состояния будущей Scene Render integration.

Перед локальным тестом:
- Сначала обнови документацию, handoff и этот prompt с точной командой сборки/запуска для реального актуального source tree.
- Подготовь короткие терминальные блоки, обычно 5–15 строк максимум.
- Не присылай длинные Python scripts и многострочные гигантские shell pipelines.
- Сначала коротко зафиксируй vulkaninfo --summary / driver / API / device name и факт наличия validation layers. Не проси полный дамп vulkaninfo.
- Запусти fixed-time/fixed-camera сцену, чтобы сравнивать одинаковые кадры.
- Сделай baseline vs analytic path A/B; зафиксируй input parameters, output/effect extent и screenshot.
- Проверяй normal-incidence opacity/radiance, long radial chords, grazing rays, near-side/far-side disk, photon-ring region, outer edge и flicker.
- Удостоверься, что старые cyan/arc/holo/meteor overlays не удваиваются.
- Запиши GPU timestamps отдельно для Scene Render и post-processing; FPS сам по себе недостаточен.
- Сделай несколько одинаковых измерений после warm-up и сравнивай медиану; записывай GPU/CPU timings, FPS, resolution, scale, driver и commit SHA.
- Не называй CPU tests или SPIR-V compile доказательством GPU correctness.
- Не обещай 60 FPS до фактического измерения.

RX 5600 XT tests не нужно выполнять сейчас — только после реальной native integration.

## 8. Документация и Git workflow

Каждое значимое изменение сопровождай обновлением соответствующей документации в той же ветке/PR:

- algorithm/math → docs/ANALYTIC_LENSING_COORDINATE_AUDIT.md;
- disk integration/material/transfer → docs/ANALYTIC_DISK_INTEGRATION_AUDIT.md;
- binary reader/upload → docs/LUT_BINARY_FORMATS.md;
- переход между чатами → docs/CHAT_HANDOFF.md и docs/NEXT_CHAT_PROMPT.md;
- архитектура/сборка/состояние native source → соответствующие project docs, DEVELOPMENT_PLAN и AGENTS/skills, когда это затронуто.

Всегда различай:
- локальный пользовательский source;
- GitHub remote branches;
- проверенные CI commits;
- source code compilation;
- GPU runtime and image validation.

Не заявляй, что local build, screenshots или GPU timings выполнены, пока пользователь не предоставил свежий результат или реальный tool execution не подтвердил его.

**Не выполняй**:
- git reset --hard;
- force-push;
- удаление/перезапись local user edits;
- слияние PR #2/#3 без анализа overlap с local integration;
- восстановление старого volume raymarch;
- длинные диагностические команды, если можно прочитать файлы на GitHub.

Начни с проверки live GitHub состояния, затем продолжай с первого ещё не завершённого пункта. Отвечай пользователю по-русски, коротко и предметно; сообщай конкретные commit SHA, CI run и ограничения.
 
## 9. New verified checkpoint — 2026-11-30

This is newer than the initial repository snapshot in this prompt.

- The live remote has six branches: `main`, `work/analytic-lensing-disk-prototype`, `work/analytic-lensing-coordinate-fix`, `fix/analytic-disk-gaussian-direction`, `docs/github-first-agent-workflow`, and `docs/github-first-agent-workflow-prototype`.
- All six current branch trees were inspected recursively. None contains C/C++ source files or a build entry point (`xmake.lua`, `CMakeLists.txt`, `Makefile`). The remote `integration/upstream-azpepoze-dbc43d6` branch is absent.
- The known import merge `b2cc18fec415a054c7aced032fa503cf2ba583a8` is still documented as local-only. Do not treat it as available source until that branch/commit is actually visible and fetched from GitHub or the user provides the source tree.
- PR #2 is still open/draft on `work/analytic-lensing-coordinate-fix`; PR #3 is open/draft; a follow-up live metadata read reports mergeable=true; PR #4 is closed without merge. Do not merge any of them as part of this task.
- Latest observed CI before this documentation checkpoint is [run #42](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46464614242): 46 Python tests passed in 13.158 s; the Vulkan 1.2 helper-include fixture compiled and passed SPIR-V validation. This does not compile a native Scene Render or execute on a GPU.

### Required next action

The native C++ source tree already exists in the user's local integration branch; the limitation is that this chat's GitHub-only view cannot inspect that local ref yet. Do not describe the project as lacking C++ source, re-import upstream or create a standalone demo. Obtain the exact committed integration tree through a normal non-force branch push or git bundle, then inspect its live HEAD, ancestry, tree and local changes before editing. Do not request the RX 5600 XT test until the native application builds, loads both LUTs and uses them in its Scene Render.


## 10. Critical correction: the source tree is already local

The user clarified that the imported AzPepoze C++20/xmake source tree is present in ~/src/purple-hole-wallpapers on integration/upstream-azpepoze-dbc43d6 (497 imported files). The initial source import merge is b2cc18f...; a later local merge is reported as 58efff8, titled Merge analytic lensing and disk thickness prototype. The latter is a short prefix and needs its full SHA from the local repository.

The absence of this ref in GitHub is a session access limitation, not project source absence. ~/src/linux-wallpaperengine is a separate checkout and must not be used as a substitute. See docs/NATIVE_RUNTIME_SOURCE_MAP.md for the real pinned-upstream paths and migration boundaries. Do not create a replacement runtime or repeat the import.


## 11. Backend reuse/replacement — обязательное уточнение

Сохраняем полезные CLI/app policy, CPU update/time/input, scene math/camera/animation, pure parsing и необходимые CPU asset decoders. Заменяем Sokol App window lifecycle и Sokol GFX resources/passes на Xlib + собственный Vulkan 1.2 context/device/queues/swapchain/command buffers/synchronization/render targets. X11 plugin — лишь набор вспомогательных XRandR/EWMH/pointer операций вокруг уже существующего Sokol окна. GpuDeviceManager только перечисляет physical devices через отдельный VkInstance; это не renderer. Scene2DRuntime/Layer/ImageLayer и AssetManager содержат Sokol handles, поэтому их нельзя считать backend-neutral. Slang используется для runtime shader compilation; целевой путь — GLSL 450 → SPIR-V at build time.

Полная карта: docs/NATIVE_BACKEND_MIGRATION_MAP.md. Первый code этап после доступа к точному local tree: baseline/ancestry check, затем CPU-only C++ LUT reader и tests в существующем xmake project. Не переходить к RX 5600 XT до working native app с LUT sampling.


## Latest live verification — 2026-11-30 (Actions #51)

This checkpoint supersedes the older run-#42 observation in section 9.

- PR #2 is still open/draft. Its verified source/test commit is `af9e4223ed091aa1a09143fa2414de84cab57e30` on `work/analytic-lensing-coordinate-fix`.
- GitHub Actions run [#51](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46469689085) passed on that exact commit: all 46 Python tests, Vulkan 1.2 compilation of the analytic helper include fixture, and SPIR-V validation.
- The run does not compile or execute the native C++ application and does not validate the actual Scene Render entry point, Vulkan descriptors, 1D image upload, GPU output or timing.
- PR #3 is still open/draft at head `66547c0380949f8df8e6094c9336998f9a1eb67f`. Neither PR has been merged.
- The six published branches remain the documentation/prototype branches; `integration/upstream-azpepoze-dbc43d6` is not present remotely. The user-confirmed 497-file C++20/xmake tree exists locally and must be obtained without force-pushing or including uncommitted work unexpectedly.
- No RX 5600 XT test is justified yet.

**Continue:** obtain the exact committed local integration tree via a normal non-force branch push or git bundle. Then inspect its HEAD, both parents/ancestry, working-tree changes and overlap with PR #2 before implementing the C++20 LUT reader in the existing application. Do not re-import upstream or create a separate demo runtime. Keep the two-pass Scene Render → HDR RGBA16F → Post path and keep the old volume raymarch disabled.


## 12. Latest source and CI checkpoint — 2026-11-30

- Generator hardening commit: `fccb4193ee30bdeea95e58770bb15cddcbce2a3a`; it rejects non-finite seed, color mix, radius, scale-height and alpha parameters before sampling/writing.
- Regression tests were added in `f71f1f4931950595f770947cd213caa4fa60b1ca4`; `9f4d1f30bd310d96d51be985f7156a795b619f08` only removes trailing whitespace from that test file.
- GitHub Actions [run #55](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46471927967) completed successfully on the tested source/test revision: 48 Python tests passed in 11.046 s; the Vulkan 1.2 analytic include fixture compiled and passed SPIR-V validation.
- This remains CPU/reference + helper-compile CI. It does not validate native C++, the real Scene Render, Vulkan image upload, descriptors or GPU output.
- PR #2 remains open/draft. PR #3 remains open/draft. Do not merge either until local integration overlap is inspected.
- The existing user-local C++ tree is still not published. Obtain the exact committed local branch using a normal non-force push or git bundle; then inspect full HEAD, ancestry, working-tree status and diff before editing.

Next implementation boundary is unchanged: CPU-only C++20 LUT reader in the existing imported application; malformed-file tests; then 1D Vulkan LUT images/descriptors/upload; then the actual GLSL 450 Scene Render stage and two-pass HDR/Post integration. Do not build a parallel demo runtime, restore the old disk volume raymarch or request RX 5600 XT testing yet.
