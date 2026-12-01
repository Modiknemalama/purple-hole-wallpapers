## Latest checkpoint — 2026-12-01 — CPU trajectory audit

The disk-height/ring A/B did not remove the lower front/back merge. A CPU-only reference now replays the original variable-step loop from \`scene/shaders/singularity/raymarch.frag\` beside the current two-segment analytic path:

- \`tools/compare_ray_trajectories.py\` compares the original 80-step ODE and the current LUT-angle / Euclidean-closest-point path for fixed camera rays from the committed material.
- \`tools/tests/test_trajectory_comparison.py\` is discovered by the existing Python unittest CI step; no display, Vulkan device or GPU is required.
- \`docs/RAY_TRAJECTORY_COMPARISON.md\` records the method, six-ray corpus, measurements and proposed next step.

Key measured case, UV (0.620, 0.440): the legacy ODE crosses the disk plane at XZ radii 7.2601 and 10.6030. The current broken ray crosses at 7.2886 and 7.2655. The near crossing is close, but the far crossing is displaced by 3.3375 units and collapses onto the near crossing. For this ray, legacy minR=3.0082 and Schwarzschild r_turn=3.0470, whereas the analytic path bends at its Euclidean closest point B=3.5620.

A second grazing ray misses a legacy annulus crossing entirely in the current broken-ray model. For weak-field rays that escape within the old 80-step budget, total bend angles are within about 0.02 rad in this sample set. Therefore the measured issue is primarily intermediate path shape / pericenter placement, not simply the far-field total bend angle.

**Next stage:** design and validate a bounded trajectory profile \(r(b,\phi)\) (or equivalent) on CPU first. Compare LUT-interpolated radius and disk-plane crossing locations against both the original 80-step visual algorithm and a higher-resolution CPU reference. Only after convergence/error bounds are established should a compact GPU lookup replace the Euclidean broken path. Do not restore the full per-pixel gravitational ODE loop or the old disk-volume march.

Verification: code/test commit 248d294b33bb63c09e40b162dc667b7ef20c7ba3 passed GitHub Actions [#46735957737](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46735957737), with all 39 job steps successful. The Python reference step ran 62 tests and all passed, including the new six-ray trajectory replay/regressions. Native C++ LUT/Vulkan uploader, GLSL/SPIR-V, Xlib/Vulkan smoke tests, HDR extent and the two-pass Scene→HDR→Post probe also passed. This is build/test verification only: no GPU image has been accepted, the diagnostic path is not integrated into the main application, and the complete main executable is not built by CI. PR #5 remains Draft/unmerged.

---

# План разработки Purple Hole Wallpapers

## Текущая контрольная точка — 2026-12-01 — background lensing + active starfield (HEAD c152686)

### GitHub и CI
- Feature branch: `work/native-lut-binary-loader`, current HEAD `c1526861b81e74685083cf8880c34eafbd4cebfc`.
- PR #5 открыт, Draft, не слит.
- Current-head Actions run [#46711153767](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46711153767) — `success` на точном HEAD `c152686`. Прошли Python reference tests, C++ LUT reader, Vulkan LUT uploader, production Scene shader compile/SPIR-V validation, Xlib/Vulkan harnesses, HDR extent test и двухпроходный Scene→Post probe build. Полный main executable всё ещё не собирается и не запускается этим CI.

### Реально выполнено
- Native Xlib/XRandR + Vulkan 1.2 context/swapchain/frame-loop и test harnesses.
- Строгие Python/C++20 декодеры GARG1DLT/GARG1DMT, Vulkan 1D upload и фиксированный Scene UBO/descriptor ABI.
- Два per-frame HDR RGBA16F Scene targets, отдельный Post descriptor/pipeline и opt-in Scene→HDR→Post путь в диагностическом presenter.
- Analytic Scene GLSL с LUT broken-ray аппроксимацией и ordered Gaussian-coordinate disk integration.
- GPU timestamp queries для Scene и Post; runner генерирует benchmark LUT binary files, загружает их через native reader и сохраняет per-frame CSV/сводки.
- Sync Validation target runs на RX 5600 XT подтверждены: 12/12 полного sweep и 9/9 focused retest успешны, у всех 0 validation errors/warnings.

### Benchmark evidence
- Полный sweep: Scene 55/65/70/75/80/100% × Post minimal/spatial27, один повтор. Scene median 0.9903 ms (55%) → 2.2292 ms (100%); spatial27 Post median 0.8108–1.1521 ms.
- Focused retest: 65/70/75% × minimal Post, 20 s × 3 повтора. Scene median 1.0487 / 1.1945 / 1.4203 ms; Post median 0.1284 / 0.1323 / 0.1430 ms; combined P95 1.2020 / 1.3458 / 1.5891 ms.
- Первоначальный 70% Post spike 0.6872 ms не воспроизвёлся (retest 0.1323 ms). 80% — кандидат для visual A/B, не утверждённый default.
- Sync Validation подтверждена источником harness, включением `VK_LAYER_KHRONOS_validation`, переменной `VK_LAYER_ENABLES` и наличием слоя 1.3.275 в обоих `system_info.txt`.

### Открытые пункты
1. Background direction selection and the active legacy multi-scale starfield are wired: lensed pixels use the bent outgoing direction, direct pixels retain the incoming direction. The default-disabled nebula/atmosphere remain omitted. Four local Python regression tests and direct production Scene shader compile/SPIR-V validation passed; current-head CI also passed. RX 5600 XT visual verification is still pending. Existing Scene benchmark timings predate this starfield port.
2. Численная GPU/CPU сверка фактического GLSL quadrature, adversarial rays и bounds стоимости shader loops.
3. Deterministic screenshots, A/B с legacy reference и visual acceptance; Scene scale не выбран.
4. Production LUT/typed SceneState и Vulkan lifecycle ещё не подключены к `src/app/main.cpp`.
5. Main executable по-прежнему Sokol App/GFX + runtime Slang; complete main-target build/run CI отсутствует.
6. Sokol/Slang/audio и лишние generic upstream subsystems не удалялись; dependency/callgraph audit остаётся предварительным.

### Legacy scene visual audit — 2026-12-01

Detailed source-to-target comparison: [docs/LEGACY_SCENE_VISUAL_AUDIT.md](LEGACY_SCENE_VISUAL_AUDIT.md).

Key findings:
- The legacy fragment shader is a deterministic variable-step ray/ODE integrator, not stochastic path tracing. Its current preset uses 80 iterations.
- Legacy `uThick=0.01` does not enter the old volume branch (`uThick > 0.01`); the active disk base is sampled at plane crossings. Do not revive the old thickness march.
- The replacement uses offline GARG1DLT deflection data, a two-segment broken-ray approximation, analytic annulus intersections, bounded Gaussian-coordinate quadrature, a radial GARG1DMT material profile and ordered Beer–Lambert transfer.
- The averaged material LUT preserves the smooth radial core, not the instantaneous azimuthal turbulence. The active legacy starfield is now ported into the analytic shader and uses the bent background direction; target-GPU A/B remains pending. Active disk arcs, meteors, cyan accents, dust/embers and enabled Post effects still need selective restoration/A-B review.
- The analytic diagnostic background selects the bent outgoing direction for lensed rays and ports the active legacy starfield. Updated-head CI, local regression tests and direct shader/SPIR-V checks passed; RX 5600 XT visual verification remains pending.

### Следующий порядок работ
1. Запустить native Scene→HDR→Post probe на RX 5600 XT с настоящими GARG1DLT/GARG1DMT LUT и фиксированными camera/phase; проверить направление и смещение звёздного фона. Python regression, production Scene shader compile/SPIR-V и current-head CI уже пройдены.
2. Сделать deterministic analytic-core vs legacy-reference A/B с одинаковыми camera/phase/output/color settings; оценить тень, диск, far-side crossings и photon ring, прежде чем принимать smooth core или выбирать Scene scale.
3. Выполнить GPU/CPU numerical comparison по фиксированному ray corpus и записать error budget.
4. Повторить Scene GPU timings: прежние замеры RX 5600 XT сделаны до starfield port.
5. Только после visual acceptance smooth core восстанавливать активные детали старой сцены по одной как отдельные ограниченные overlays; старый volume raymarch не возвращать.
6. Подключить production Scene/Post, LUT assets и typed SceneState к main application lifecycle, затем добавить full executable build/run gate и контролируемо сузить source/dependency set.

> Следующие датированные checkpoint-разделы ниже сохранены как история. Их старые TODO и “pending” формулировки описывают более раннюю стадию и superseded этой контрольной точкой.

## Historical checkpoint — 2026-12-01 — first full GPU timestamp sweep on RX 5600 XT

### Что выполнено

- Пользователь запустил `tools/run_vulkan_benchmarks.sh --skip-tests` на AMD Radeon RX 5600 XT (RADV NAVI10), HDMI-A-0, 1920×1080.
- Все 12 комбинаций (6 Scene scales: 55/65/70/75/80/100% × 2 Post profiles: `minimal` / `spatial27`) успешно завершились.
- В каждом варианте созданы два frame-slot HDR `RGBA16F` target. GPU timestamps включены: 64 valid bits, timestamp period 10 ns.
- Каждый прогон выдал 604–605 presents; после исключения первых 120 кадров осталось 484–485 samples.
- Все прогоны показали 0 зарегистрированных Vulkan validation errors и 0 warnings. **Активация SyncVal подтверждена:** `tests/vulkan_scene_probe_smoke.cpp` устанавливает `vulkan_config.enable_validation = true`; `VulkanContext::createInstance()` перечисляет доступные слои и включает `VK_LAYER_KHRONOS_validation` в `VkInstanceCreateInfo`, если он найден; `system_info.txt` обоих прогонов показывает установленный слой версии 1.3.275. Пользователь задавал `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`, поддерживаемый этой версией. Значит, оба запуска действительно прошли с Synchronization Validation.

### Сводка результатов

| Scene scale | Scene median ms | Post minimal median ms | Post spatial27 median ms | Combined P95 minimal / spatial27 ms |
|---:|---:|---:|---:|---:|
| 55% | 0.9903 | 0.1241 | 0.8815 | 1.1379 / 1.8955 |
| 65% | 1.0570 | 0.1287 | 1.1521 | 1.8260 / 2.3343 |
| 70% | 1.2964 | 0.6872 | 0.9031 | 2.3147 / 2.7776 |
| 75% | 1.4322 | 0.1439 | 0.9496 | 2.2680 / 2.8240 |
| 80% | 1.5645 | 0.1429 | 0.9765 | 1.7297 / 2.9821 |
| 100% | 2.2292 | 0.1441 | 0.8108 | 2.4280 / 3.4340 |

### Выводы и ограничения

- Scene median вырос с 0.9903 ms при 55% до 2.2292 ms при 100%. 80% даёт примерно 1.56 ms на текущем analytic diagnostic Scene shader.
- Synthetic `spatial27` Post стоит примерно 0.81–1.15 ms median и не является портом production Post.
- `minimal` Post обычно показывает 0.12–0.14 ms, но значение при 70% — 0.6872 ms. Один повтор не позволяет отличить системный выброс от стабильной стоимости; нужны повторные замеры.
- 80% — кандидат для следующего visual/performance сравнения, а не утверждённое разрешение по умолчанию.
- Это измерение двух GPU pass ranges, не готового wallpaper-приложения, compositor/scanout latency или финального качества изображения. Не выводить из FIFO presents фактический предел FPS.

### Следующие шаги

1. Повторить sweep минимум с 3 повторениями; отдельно проверить нестабильность `minimal` при 70% и хвосты Combined P95.
2. Проверить явную активацию validation layer в `system_info.txt` / логах первого результата.
3. Получить детерминированные captures и сравнить резкость/алиасинг тонкого диска, дуг и photon-ring на 55/75/80/100%; после этого выбрать Scene scale.
4. Продолжить исправление background lens mapping и сверку GPU quadrature с CPU reference corpus.
5. После стабилизации диагностической сцены интегрировать native Scene/Post, production LUT assets и typed SceneState в application lifecycle. Не удалять Sokol/Slang до успешной сборки и запуска native application.

## Historical checkpoint — 2026-12-01 — focused repeated GPU benchmark

### Повторный запуск

Пользователь запустил на AMD Radeon RX 5600 XT (RADV NAVI10), HDMI-A-0, 1920×1080:

```bash
VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT \
bash tools/run_vulkan_benchmarks.sh --skip-tests \
  --scales "65 70 75" \
  --post-modes minimal \
  --seconds 20 \
  --repeats 3
```

Результат: `/tmp/gargantua-vulkan-bench-20261201-194428`.

- Все 9 прогонов прошли; каждый сообщает 0 Vulkan validation errors и 0 warnings.
- Временные метки GPU работали: valid bits=64, period=10 ns; 1204–1205 timestamp records на каждый прогон.
- После отсечения 120 warm-up кадров отчёт содержит 3254–3255 samples на каждый Scene scale, суммарно по трём повторам.
- Второй повтор меняет порядок Scene scales; результаты не показывают систематического скачка Post на 70%.
- Активация SyncVal подтверждена тем же кодовым путём (`enable_validation = true` + добавление слоя в `VkInstanceCreateInfo`, если он доступен) и `system_info.txt`, где слой версии 1.3.275 присутствует. Все 9 вариантов завершились с 0 validation errors / warnings.

### Повторные результаты

| Scene scale | Samples | Scene median ms | Post minimal median ms | Combined P95 ms |
|---:|---:|---:|---:|---:|
| 65% | 3254 | 1.0487 | 0.1284 | 1.2020 |
| 70% | 3255 | 1.1945 | 0.1323 | 1.3458 |
| 75% | 3254 | 1.4203 | 0.1430 | 1.5891 |

### Выводы

- Первоначальное значение Post minimal 0.6872 ms при 70% не воспроизвелось. Три повтора дали 0.1323 ms — рядом с 65% (0.1284 ms) и 75% (0.1430 ms). Считать исходный скачок постоянной стоимостью 70% больше нельзя; это единичный transient/outlier.
- Scene median растёт монотонно. Между 65% и 75% время выросло примерно на 35.4%, тогда как число пикселей — примерно на 33.1%. Это ожидаемая близкая к пиксельной нагрузке зависимость для текущего analytic diagnostic shader.
- Post minimal остаётся почти постоянным, так как Post всегда работает в полном 1920×1080 extent независимо от Scene scale.
- Это три повтора только для 65/70/75% и Post minimal; это не полный трёхкратный повтор всей матрицы из 12 вариантов. Финальное разрешение пока не выбрано.

### Предыдущий полный sweep

Первый полный benchmark `/tmp/gargantua-vulkan-bench-20261201-193531` включал 55/65/70/75/80/100% и Post minimal/spatial27 по одному повтору. Все 12 вариантов прошли, и получены первые independent Scene/Post GPU timings. Первый 70% / minimal Post result оказался единичным выбросом, как показал retest выше. Детальная таблица обоих запусков находится в `docs/VULKAN_BENCHMARKS.md`.

### GitHub / CI

- PR #5 остаётся open/Draft; integration branch не изменялась.
- Feature head документации: `5f2ce0e302916ca40708b0481d6300bbff1f9e42`.
- GitHub Actions run [46694379148](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46694379148) на этом HEAD завершился `success`.
- Пользовательский фрагмент benchmark не показывает содержимое `benchmark_manifest.txt` и `git rev-parse HEAD`; manifest из нового result directory может подтвердить точную ревизию, на которой был сделан тест.

### Следующие шаги

1. Проверить явную активацию validation layer в `system_info.txt` и run logs обоих benchmark directories.
2. Выполнить deterministic image capture и сравнить резкость/алиасинг тонкого диска, дуг и photon-ring при 55/75/80/100%; только после этого выбирать default Scene scale.
3. Продолжить background lens mapping и сверку GPU quadrature с CPU reference corpus.
4. Интегрировать native Scene/Post, production LUT assets и typed SceneState в application lifecycle; не удалять Sokol/Slang до успешной сборки и запуска native application.
5. Сохранить PR #5 Draft; не мержить без отдельного согласия пользователя.

## Historical checkpoint — 2026-12-01 — RX 5600 XT two-pass smoke and GPU activity sample (before timestamp benchmark)

### Implemented and exercised on the target GPU

- `scene/shaders/singularity/scene_analytic.frag` now executes as the Scene Render fragment shader in the standalone native two-pass harness. It builds camera rays, applies critical-impact capture, samples the deflection LUT, constructs the bounded broken-ray approximation, and calls analytic disk quadrature on both straight legs.
- `analytic_disk_quadrature.glsl` carries ordered Gaussian-coordinate nodes and one front-to-back transmittance through disk intervals and both broken-ray legs.
- Two frame-slot `RGBA16F` Scene targets were created at 1056×594 (55% of 1920×1080); matching Post descriptor sets sampled the corresponding frame-slot image; the separate Post pass wrote to the swapchain.
- Latest user command: `bash tools/test_vulkan_scene_probe.sh --seconds 30 --output HDMI-A-0`. Result: 1805 presents/30 s (~60.17 FPS), FIFO `B8G8R8A8_UNORM` swapchain, 0 swapchain recreations, 0 X11 resize events, 0 Vulkan validation errors and 0 warnings; exit code 0.
- The live-tested code baseline was feature HEAD `1c06aff8c84547148005675e121607e858c4a5bb`. PR #5 remains open/Draft. CI run [46664270273](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46664270273) passed on that code baseline; documentation-only commits after it require their own current Actions check.

### Coarse GPU activity sample — not a timing benchmark

A concurrent `amdgpu_top --json -s 500 -n 72` stream was summarized after 72 samples (500 ms each):

| Metric | Average | P95 | Maximum |
|---|---:|---:|---:|
| GFX activity | 6% | 12% | 13% |
| Memory activity | 1.8% | 3% | 4% |

The monitor ran for about 36 seconds around a 30-second live probe. It started before the test and finished afterward, so the aggregate includes startup/compile and idle-tail samples as well as the actual run. These figures are device-global activity percentages, not process attribution and not GPU pass duration. They do not directly reconcile the roughly 20% desktop task-manager display, which may represent a different engine or sampling window. FIFO presentation at about 60 Hz also caps the observed frame rate and is not an uncapped performance result.

### What the current image and test still do not prove

- The smoke still uses synthetic in-memory data: 16 deflection entries from 0 to 0.015 radians and a flat material LUT. It does not load generated production `GARG1DLT` / `GARG1DMT` files.
- `scene_analytic.frag` still samples the background using the original `rayDirection` rather than a verified lensed/asymptotic direction. The stars/nebula therefore are not yet gravitationally remapped.
- The photon-ring term is a visual Gaussian heuristic, not a full higher-order image. The smooth core still omits legacy grooves, turbulence, arcs, meteors and holographic overlays.
- This is a standalone diagnostic harness, not the production wallpaper application. The main executable still uses the upstream Sokol App/GFX and runtime Slang path.
- There are no Vulkan GPU timestamp queries yet. The monitor cannot distinguish Scene from Post or produce GPU milliseconds. CPU/GPU quadrature agreement, final screenshots/A-B, real assets and application integration are also pending.

### Next work — ordered

1. **Measure per-pass GPU time.** Add Vulkan timestamp query pairs around Scene Render and Post; use per-frame-slot query resources and collect only after the matching fence signals. Respect `timestampValidBits` / `timestampPeriod`, handle wraparound, skip warm-up and print aggregate GPU milliseconds (median/P95/max), not per-frame output. Do not stall the queue with device-idle waits for every frame.
2. **Profile scale sensitivity.** First measure the current 55% Scene target; then compare selected 70% and 100% scales while keeping Post at output resolution. Separate Scene time from Post time.
3. **Load real LUT binaries.** Generate and decode the actual deflection/material tables, validate file headers/physical metadata against the fixed Scene UBO, and feed the payloads through the existing native readers/uploader. Do not add binary assets to the repository until the runtime asset path and defaults are fixed.
4. **Fix background lens mapping.** Derive the outgoing/asymptotic direction consistently with the bounded broken ray, then verify bend sign and orientation against a high-contrast coordinate/star field before visual tuning.
5. **Validate analytic integration.** Compare GLSL results against the CPU reference corpus for vertical, shallow, steep and negative-vertical rays, both annulus intervals and both broken-ray legs. Record observed node counts; optimize only within a documented numerical error budget.
6. **Restore visual detail in layers.** Capture deterministic output and A/B it against the legacy scene, then add selected grooves/turbulence, arcs, meteors and holographic sweeps as separately bounded layers. Do not restore volumetric raymarching for disk thickness.
7. **Integrate into the application.** Connect the native Scene/Post path, LUT assets and typed SceneState to the imported application lifecycle. Only after a successful native application build/run remove Sokol/Slang and unused upstream features in controlled stages.



## Historical checkpoint — 2026-12-01 — Swapchain synchronization and present fences

### Fixed acquire/layout synchronization hazard

The first target-device Synchronization Validation run reported repeated `SYNC-HAZARD-WRITE-AFTER-READ` diagnostics on the acquired swapchain image’s automatic initial-layout transition. The old harness still returned success because it did not count callback errors.

- Commit `a0f9382308b97dc0d093ddb6a4801e4b6f468de2` aligned the external render-pass dependency stage with the `COLOR_ATTACHMENT_OUTPUT` acquire-semaphore wait stage.
- Commit `fa344a283b779132826b3b0188f4a941a4061946` added validation warning/error counters and made the smoke harness return failure when validation errors are present.
- Subsequent target-device runs reported zero validation errors and zero warnings.

### Resize/recreation verification completed on the pre-present-fence path

The resize test was already performed successfully; it is not an outstanding test for that implementation:

- Visual 60-second run: 1920×1080 → 1680×1050 → 1920×1080; 3587 accepted presents, 2 swapchain recreations, 2 X11 resize events and 2 RandR geometry events. The user confirmed the dark-purple frame remained visible.
- 60-second Synchronization Validation run on the prior image-reacquire-based presenter: 3583 accepted presents, 2 swapchain recreations, 1 X11 resize event, 2 RandR geometry events, final 1920×1080, 0 validation errors and 0 warnings.
- The return to 1920×1080 in the SyncVal run was handled after acquire/present returned `SUBOPTIMAL`; it did not produce a second logged ConfigureNotify. The swapchain nevertheless recovered to the final extent.

These results establish real resize handling and a clean SyncVal resize path for the implementation that preceded `VK_EXT_swapchain_maintenance1`.

### Present-fence implementation and target-device tests

The target RX 5600 XT advertises instance `VK_EXT_surface_maintenance1`, device `VK_EXT_swapchain_maintenance1` and the `swapchainMaintenance1` feature. The harness explicitly confirmed that the extension-enabled present-fence path was active.

| Run | Duration | Accepted presents | Swapchain recreations | Resize events (X11 / RandR) | Validation errors / warnings |
|---|---:|---:|---:|---:|---:|
| Static A | 30 s | 1805 | 0 | 0 / 0 | 0 / 0 |
| Static B | 60 s | 3604 | 0 | 0 / 0 | 0 / 0 |
| Static C | 60 s | 3604 | 0 | 0 / 0 | 0 / 0 |

All three runs printed `VK_EXT_swapchain_maintenance1 present fences enabled`, confirmed `VK_LAYER_KHRONOS_validation enabled`, and passed. The two 60-second runs completed normal harness shutdown without printed shutdown errors.

The new code waits on an image-indexed present fence before reusing that image’s binary render-finished semaphore. During swapchain recreation and shutdown it waits for outstanding present fences separately from `vkDeviceWaitIdle`, which retires graphics submissions. If the extension/feature is absent, it retains the image-reacquire fallback.

### Remaining verification boundary

- **Completed:** resize/recreation with SyncVal on the pre-present-fence path.
- **Completed:** static-extent steady-state and shutdown checks with present fences enabled, at 30 seconds and twice at 60 seconds.
- **Not yet completed:** resize/recreation with present fences enabled. The successful earlier resize test must remain recorded as passed; it must not be requested again as if never run. One extension-specific resize run is useful only to verify the new retirement branch under replacement.
- Present fences establish safe reuse/destruction of associated presentation resources and wait-semaphore payloads; they do not prove physical scanout completion.

At this historical checkpoint the HDR Scene Render owner had not yet been added. The current top checkpoint records its implementation. The extension-specific swapchain resize gap remains separate and should be closed before full application integration; the earlier resize test remains valid evidence for the acquire/reacquire path.

## Historical checkpoint — 2026-11-30 — Continuous Vulkan present loop

Последнее подтверждённое состояние локального репозитория по выводу пользователя:
- Branch: `integration/upstream-azpepoze-dbc43d6`.
- Pulled fast-forward: `be9e721..9b29bd6`; рабочая копия обновлена до `9b29bd65fb87f79d804c99d223f8aeff3904dc3c`.
- Пользователь успешно запустил compile-only и live smoke tests после pull.
- GitHub Actions для `9b29bd6`: run `46503349638`, conclusion `success`.

### Target workstation and already confirmed milestones

- Linux Mint 22.3 Cinnamon/X11, display `:0`, output HDMI-A-0 at 1920×1080.
- AMD Radeon RX 5600 XT (RADV NAVI10); Vulkan API reported by driver: 1.4.318; application requests Vulkan 1.2.
- Xlib: 14 display-independent tests passed; live window geometry/EWMH/pointer/resize/expose checks passed.
- Vulkan bootstrap and one-shot present passed. A dark-purple frame was previously visually confirmed on the desktop with Nemo Desktop running. This does **not** by itself prove uninterrupted visibility for the full continuous test intervals.
- `VK_LAYER_KHRONOS_validation` is not installed/enabled on the target workstation.

### Continuous presenter — latest user-run results

The user ran:

```bash
git pull --ff-only
bash tools/test_vulkan_frame_loop.sh
bash tools/test_vulkan_frame_loop.sh --seconds 30 --output HDMI-A-0
bash tools/test_vulkan_frame_loop.sh --seconds 60 --output HDMI-A-0
```

Compile-only harness succeeded. Both live runs created a 1920×1080 swapchain with 4 images, `B8G8R8A8_UNORM`, FIFO; device was AMD Radeon RX 5600 XT (RADV NAVI10), with two frame slots and one present-wait semaphore per swapchain image.

| Run | Accepted present operations | Approx. rate |
|---|---:|---:|
| 30 seconds | 1804 | 60.13/s |
| 60 seconds | 3605 | 60.08/s |

For both runs:
- `X11 Ignoring no-op ConfigureNotify (extent unchanged: 1920x1080)` was logged.
- `Swapchain recreations: 0`.
- `X11 resize/output events: 0`.
- `Final swapchain extent: 1920x1080`.
- `Vulkan continuous frame-loop smoke test: passed`.

This confirms that the updated harness no longer treats the initial same-extent ConfigureNotify as a real resize and that the clear/present loop continued for 60 seconds without a reported runtime failure. The ~60 accepted present operations/s is consistent with the selected FIFO presentation mode; it is **not** a performance measurement of the final scene renderer.

The user's pasted logs do not explicitly confirm that the purple frame remained visually visible for every second of the 30- and 60-second intervals. Keep uninterrupted visual confirmation pending.

### What these runs do not test

No actual size change occurred: there were zero resize/output events and zero swapchain recreations. Therefore the following remain unverified on the target device:
- handling of a real X11/RandR output geometry change;
- recreation at a different extent;
- return to 1920×1080 after changing resolution;
- presentation/resource lifetime behavior during repeated recreation.

### Current implementation and known synchronization limitation

- `VulkanPresenter` uses two frame slots, one image-acquired semaphore and fence per slot, and one render-finished semaphore per swapchain image.
- Tracks the most recent graphics fence associated with each acquired swapchain image.
- Resets the frame fence only after successful image acquisition and immediately before submission.
- Uses 100 ms bounded image acquisition to keep the X11 event loop responsive.
- Handles OUT_OF_DATE/SUBOPTIMAL and recreates using `oldSwapchain`; pauses for zero extent.
- No queue/device idle call in the steady-state frame loop. `vkDeviceWaitIdle` remains in recreation/shutdown fallback.
- `VK_EXT/KHR_swapchain_maintenance1` presentation fences are not enabled. The current retirement fallback is a known limitation; do not treat `vkDeviceWaitIdle` as a formal signal that all presentation-engine operations have completed.
- Validation layers are unavailable on the target workstation; synchronization/lifetime validation has not yet been performed there.

### Next verification sequence

1. **Visual continuity:** during a continuous run, confirm that the expected dark-purple frame remains visible on the desktop for the entire interval, with Nemo Desktop still running.
2. **Real resize:** check the available modes for HDMI-A-0 with `xrandr --query`. During a 60-second harness run, select a different supported resolution in Cinnamon Display settings, wait for the changed extent and successful swapchain recreation in the log, then restore 1920×1080 before the process exits.
3. Confirm the log records a genuine changed extent and a non-zero recreation count. If Cinnamon does not offer another suitable mode, do not force an unsupported mode; report the available modes.
4. Check the appropriate Vulkan validation-layer package for the target Linux Mint release and run validation/synchronization checks once installed.
5. Resolve explicit present-resource retirement using swapchain_maintenance1 present fences where supported, or a formally justified Vulkan 1.2-compatible deferred-retirement strategy.

Do not add HDR targets or Scene Render/Post shader passes until the genuine-resize path and continuous visual output are confirmed. Keep the current clear-only presenter as the narrow synchronization test target.

Дата решения: 2026-11-29  
Цель: собственная специализированная форк-реализация linux-wallpaperengine, запускающая GARGANTUA-Δ9 без отдельной установки upstream.

## 1. Границы проекта

Полный upstream source import уже выполнен в локальной ветке `integration/upstream-azpepoze-dbc43d6` и зафиксирован merge-коммитом `b2cc18fec415a054c7aced032fa503cf2ba583a8`. Integration branch опубликована на GitHub; remote main остаётся отдельной веткой и не является интеграционной. Следующий этап — проверить чистоту локального дерева, воспроизвести upstream baseline build и закончить dependency map. Через xwininfo подтверждено отдельное окно старого renderer геометрией 1920×1080, но успешный PNG capture через import -window пока не подтверждён. Предоставленное ранее изображение 1919×1041 — визуальный reference, а не native baseline. Stage 0 открыт: точная команда запуска, фактический build commit, runtime log, FPS и проверенный PNG ещё не собраны. До воспроизведения baseline не менять математику в рамках чистого API-порта. Отдельный визуальный рефакторинг линзирования и диска явно одобрен пользователем и ведётся отдельным этапом.

Это форк кодовой базы linux-wallpaperengine, а не независимый проект и не launcher-обёртка. Цель — получить прослеживаемую upstream историю и сохранить сцену, полезные X11/utility компоненты и проверенную логику; graphics abstraction Sokol сознательно заменяется небольшим native Vulkan renderer. Ветка/репозиторий должны содержать весь необходимый runtime и собираться самостоятельно.

Базовая точка исследования: AzPepoze/linux-wallpaperengine, commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`. PR [Gargantua-Delta9 #1](https://github.com/Modiknemalama/Gargantua-Delta9/pull/1) содержит только изменения сцены, launcher и два патча к upstream — это не полный исходный код движка. Полный runtime берётся из указанного upstream commit, а PR служит источником scene-specific изменений и проверенных исправлений.

### Входит в проект

- X11 desktop window, привязанный к выбранному монитору;
- Vulkan renderer;
- два фиксированных fullscreen pass: Scene Render и Post-processing. Исходный raymarch остаётся reference path; целевой Scene Render использует аналитическое линзирование и диск без runtime raymarching.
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

1. В локальной ветке `integration/upstream-azpepoze-dbc43d6` upstream history уже присоединена настоящим merge-коммитом `b2cc18fec415a054c7aced032fa503cf2ba583a8`. Второй родитель — закреплённый upstream `dbc43d6447609a8845817fe0d5fb5bc473bee625`; `git merge-base` у пользователя подтвердил этот SHA. Интеграционная ветка опубликована на GitHub. Сохранять GPL-3.0, copyright notices и provenance.
2. Перенести scene-specific изменения из Gargantua-Delta9 PR #1: camera limits, HDR named render target, recursive X11 window lookup и launcher behavior. Не считать PR полным деревом исходников: в нём изменено только 7 файлов.
3. Собрать и запустить форк без зависимости от внешнего бинарника upstream.
4. Построить dependency map для main target, runtime subsystems, plugins, assets, build options и platform backends.
5. Удалять по одной функциональной группе: отключить в build, удалить call sites/API, удалить зависимости, обновить тесты/документацию, собрать и проверить сцену.
6. Graphics path имеет конкретное обоснование для замены: Vulkan backend Sokol официально экспериментальный, а project target выигрывает от прямого контроля над present/frame pacing и resource lifetimes. Целевой путь — собственный native Vulkan backend; upstream Sokol implementation остаётся в истории/базовой точке, но не в итоговом runtime.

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
- параметры Scene Render/Post-processing и HDR target;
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

### Подтверждённая upstream основа (исходники импортированы локально; baseline build не проверен)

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

`xmake.lua`, `src/`, `third_party/`, upstream `LICENSE` и `.gitmodules` присутствуют в локальной integration branch после импорта. Baseline build ещё не выполнялся/не подтверждён. Сохранить xmake на начальном этапе. Удалять target dependencies вместе с неиспользуемыми исходниками. Slang runtime compiler и `slang-compiler`/`slang-rt` не должны попадать в итоговый target. Переход на CMake не является целью сам по себе и не должен смешиваться с удалением графического backend.

Итоговый target не должен линкуется с Sokol или Slang runtime. Шейдеры сцены (четыре GLSL stage) переводятся на Vulkan GLSL 450 и компилируются в SPIR-V при сборке с glslangValidator; spirv-val используется как build/test tool. На целевой системе остаются Vulkan loader/driver и X11 библиотеки.

VMA не включать автоматически: для одного RGBA16F target на каждый frame slot, небольшого числа UBO/vertex resources и swapchain objects сначала использовать явное Vulkan memory allocation. Добавить VMA только при подтверждённой пользе.


### Предварительные target boundaries

Финальную структуру определять после dependency audit. Upstream source tree уже импортирован локально, но target application ещё не реализовано и buildability не подтверждена. Не создавать параллельный skeleton; специализировать импортированную базу небольшими проверяемыми изменениями. Native Xlib window and direct Vulkan renderer are deliberate parts of the target design; create compact modules for them instead of retaining Sokol App/GFX. Upstream X11 algorithms and utility functions may be extracted/adapted where they do not depend on Sokol lifecycle.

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

1. Scene Render fragment shader пишет в intermediate image формата `VK_FORMAT_R16G16B16A16_SFLOAT`, если формат поддерживает color attachment + sampled image usage. Размер задаётся effect/render extent, а не uniform `uRes`.
2. Post-process pass читает эту image и пишет в output image соответствующего effect extent; затем готовый слой масштабируется/композится в физический swapchain extent.

При физическом output 1920×1080 и effect extent 1056×594 оба shader pass-а работают в 1056×594. Использовать фиксированную fullscreen geometry/triangle, не вводить scene graph или render graph.

### Vulkan object lifecycle

- instance + `VK_KHR_surface` + `VK_KHR_xlib_surface`;
- `VkSurfaceKHR` из native Xlib Display/Window;
- physical device и graphics/present queue family, совместимые с этой surface;
- logical device + `VK_KHR_swapchain`;
- query format features до создания RGBA16F target; не делать молчаливый fallback на RGBA8;
- traditional render passes/framebuffers для Vulkan 1.2 baseline;
- per-frame command buffer, fence и acquire/render semaphores;
- два frames-in-flight с отдельным intermediate target на frame slot;
- post pass обязательно читает target того же frame slot, который был заполнен Scene Render pass;
- явные image layout transitions и resource lifetime;
- обработка resize, `VK_ERROR_OUT_OF_DATE_KHR`, `VK_SUBOPTIMAL_KHR` и корректное завершение.

Для этого фиксированного набора ресурсов начать с явных `vkAllocateMemory`/memory type selection. Не добавлять VMA, vk-bootstrap, Volk, Vulkan-Hpp или render graph заранее. Добавить helper только если код/тесты покажут реальную сложность или повторяющийся boilerplate.

Post shader уже выполняет gamma encoding. Выбрать совместимый UNORM surface format/color space так, чтобы не получить двойную gamma conversion. HDR intermediate image не означает HDR display swapchain.

### Diagnostics

В debug build включать Khronos validation layer при наличии. Логировать GPU, driver, Vulkan version, graphics/present queue, surface format, present mode, intermediate format и размеры. Использовать timestamp queries для Scene Render и Post-processing раздельно. Validation errors и synchronization warnings блокируют этап.

## 6. Shader passes и shader toolchain

В целевой сцене только два фиксированных fullscreen pass-а. Не переносить upstream runtime shader compiler целиком.

- Использовать исходные GLSL stage файлы сцены как математический источник.
- Явно перевести четыре stage-файла на Vulkan GLSL 450: explicit locations, descriptor set/binding, typed UBOs, fragment output.
- В чистом API-порте сохранять математику reference raymarch/post. Одобренный аналитический Scene Render реализуется отдельным визуальным изменением, не смешанным с Vulkan API conversion.
- Компилировать GLSL в SPIR-V на build-time через `glslangValidator -V --target-env vulkan1.2`.
- Проверять модули через `spirv-val --target-env vulkan1.2`.
- Не линковать Slang runtime и не компилировать shader source во время работы приложения.
- UBO layout считать бинарным интерфейсом: std140, явные alignas/offsetof/static_assert; не полагаться на случайный layout glm::vec3.
- Сохранить source semantics `uRes = output_resolution × 0.55` для uniforms сцены на первом этапе; отдельно задать Vulkan effect extent. Не выводить размер image из `uRes`; проверить aspect/UV orientation на диагностическом градиенте.
- Не допустить double gamma: post shader уже содержит gamma encoding.

Сравнивать сначала Scene Render intermediate, затем итоговый post frame с baseline. Shader math changes делать отдельным изменением, не совмещать с API port.
 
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
- native Vulkan Scene Render target использует ожидаемый RGBA16F format;
- post pass читает именно именованный target Scene Render;
- effect extent действительно соответствует согласованному scale 0.55 и оба pass-а имеют ожидаемые размеры;
- фактические uniforms и их обновление соответствуют source SceneScript;
- screenshot readback сравнивается с эталоном;
- GPU/CPU timings и FPS записываются до оптимизации.

Не вводить второй renderer или самостоятельный frame scheduler для тестирования.

## 9. Этапы работ и критерии завершения

### Этап 0 — эталон сцены

- сохранить screenshot текущего рабочего результата на 1920×1080;
- зафиксировать параметры запуска, FPS и текущую конфигурацию;
- проверить, как выглядит сцена при scale 0.55.

Готово, когда есть подтверждённый native screenshot и параметры сравнения. На данный момент screenshot старого renderer не подтверждён; ранее предоставленное изображение 1919×1041 — только визуальный reference.

### Этап 1 — подготовить fork source base (source import выполнен локально)

- закреплён upstream remote и commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`;
- полный upstream source tree добавлен в локальную историю merge-коммитом `b2cc18fec415a054c7aced032fa503cf2ba583a8`;
- ветка `integration/upstream-azpepoze-dbc43d6` опубликована на GitHub;
- scene-specific изменения PR #1 ещё нужно сверить/перенести отдельными commits;
- не делать Sokol обязательным build target итогового приложения.

Source import acceptance criteria выполнены локально. Baseline build и перенос scene-specific patches — отдельные незавершённые задачи.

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
- RGBA16F Scene Render target и post-process output;
- build-time GLSL → SPIR-V pipeline;
- перенести camera/phase/pointer/click math из SceneScript в C++;
- сравнить intermediate и финальные screenshot с baseline.

Готово, когда сцена визуально и по интерактивности совпадает с исходной в согласованных условиях.

### Этап 5 — последовательное удаление подсистем

Удалять отдельными коммитами: Sokol App/GFX; runtime Slang compiler; audio; video/media; web; MPRIS; Wayland; QuickJS; unused layer types; package/VFS; generic effect graph и прочие общие функции. После каждой группы — build, launch, screenshot и runtime smoke test.

Готово, когда release build не линкует и не требует исключённые библиотеки, а сцена сохраняет поведение.

### Этап 6 — стабилизация и производительность

- проверить HDR target и оба shader pass-а;
- effect extent 0.55 от physical output (если подтверждено baseline) и 60 FPS pacing;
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

Рекурсивное сравнение Git trees закреплённого upstream и целевого main до импорта показало 497 upstream blob-файлов, 30 target blob-файлов, единственный path collision — `README.md`, и upstream gitlink `third_party/wlr-protocols` → `bf4fc79abc359eea5a0edec0ac6d4a2b2955f82a`.

Пользователь выполнил импорт в отдельном локальном clone `~/src/purple-hole-wallpapers`. Merge-коммит `b2cc18fec415a054c7aced032fa503cf2ba583a8` имеет родителей `f1e5faa80600da4e162cfe0508ecb5c210dad42c` и `dbc43d6447609a8845817fe0d5fb5bc473bee625`. Проверка `git merge-base` вернула точный upstream SHA. В staged delta было 497 added, 0 modified, 0 deleted; обязательные target docs/scene и upstream `src/app/main.cpp`, `xmake.lua`, `LICENSE`, `.gitmodules` присутствовали. Единственный конфликт README разрешён в пользу target. Import stage завершён локально.

Ветка `integration/upstream-azpepoze-dbc43d6` опубликована на GitHub. Remote `main` остаётся отдельной веткой; наличие импортированного upstream tree подтверждено именно в integration branch, не в `main`.

## Фактический статус разработки — актуализировано 2026-12-01

- Source import: опубликован на `integration/upstream-azpepoze-dbc43d6`; feature branch `work/native-lut-binary-loader` содержит диагностические Vulkan/LUT изменения и PR #5 (Draft).
- Native Vulkan/Xlib диагностический путь: реализован и target-tested. Это не означает, что он подключён к основному приложению.
- Scene→HDR RGBA16F→Post probe: выполнен на RX 5600 XT с generated benchmark GARG1DLT/GARG1DMT binary inputs и Synchronization Validation.
- Per-pass GPU timestamps: измерены. Полный sweep и focused three-repeat retest приведены в [VULKAN_BENCHMARKS.md](VULKAN_BENCHMARKS.md).
- Полная сборка/запуск main application: не подтверждены; CI собирает отдельные harnesses, а `src/app/main.cpp` остаётся на upstream Sokol App/GFX + runtime Slang lifecycle.
- Визуальный A/B, background lens remapping, GPU/CPU numerical equivalence, production asset/startup integration и окончательный Scene scale: не приняты.
- Dependency audit и удаление Sokol/Slang/audio/unused universal runtime: не завершены; сначала требуется доказанная замена main application lifecycle и полный callgraph/build audit.
- Local worktree status нельзя вывести из GitHub; перед локальной работой проверь `git status --short --branch`.

Подробности: [CHAT_HANDOFF.md](CHAT_HANDOFF.md), [UPSTREAM_FORK.md](UPSTREAM_FORK.md), [DEPENDENCY_AUDIT.md](DEPENDENCY_AUDIT.md) и [SHADER_PIPELINE_OPTIMIZATION.md](SHADER_PIPELINE_OPTIMIZATION.md).


## 10. Shader pipeline performance and pass fusion

Source review completed for the current scene shaders; no GPU measurements have been run. See [SHADER_PIPELINE_OPTIMIZATION.md](SHADER_PIPELINE_OPTIMIZATION.md).

Decision: retain two passes for the first native Vulkan renderer. The post shader performs spatial resampling (3 chromatic base samples, 8 glow samples and 16 anamorphic samples at current settings; radial rays are disabled). Fusing it into Scene Render without changing appearance would require extra Scene Render evaluations for displaced/neighbouring samples, likely costing much more than texture sampling. Do not remove the intermediate HDR image as an assumed optimization.

Source-level optimization candidate: the legacy raymarch material sets `uNebula=0`, but `nebula(vd)` is still called and evaluates multi-octave noise before its result is multiplied by zero. This optimization applies only if the legacy reference shader is still run for A/B; it is not a target Scene Render task. Profile Scene Render and post separately before reducing post taps.

Only consider selective fusion for pixel-local operations (shadow/vignette/scanline/tear/final color/grain) or coordinate warps after exact mapping. Keep gamma encoding at one defined linear-to-display boundary; the Scene Render intermediate remains linear HDR.

Resolution correction: `OUTPUT_SCALE=0.55` sets shader `uRes`; it does not allocate the render target. In the reviewed upstream, both passes use the effect-chain resolution. The named target has `scale:1`; do not claim the post pass is full physical output resolution while Scene Render is reduced. Track physical output extent, effect extent and shader uniform separately.

## 11. Одобренный аналитический рефакторинг сцены

Это решение принято пользователем 2026-11-29 и уточняет более раннее описание raymarch как целевого первого pass-а. Два-pass архитектура сохраняется, но первый pass называется Scene Render. Старый raymarch.frag остаётся визуальным reference и не должен возвращаться в production path ради толщины диска.

Целевой вариант:
- 1D LUT impact parameter → Schwarzschild deflection angle для фиксированной камеры около 24M;
- thin-lens/broken-ray аппроксимация: входящий сегмент и выходящий сегмент с поворотом на LUT-угол;
- аналитические пересечения этих сегментов с цилиндрическим кольцом диска;
- аналитическая интеграция вертикального Gaussian density по найденным сегментам и optical-depth compositing;
- сохранение второго Post-processing pass-а без преждевременного fusion.

Подробная спецификация и ограничения: docs/ANALYTIC_LENSING_DISK.md. Prototype changes уже влиты в integration branch merge-коммитом 58efff82d7360cab01fd3e86f5e2c1b7019f6707; повторно переносить ветку work/analytic-lensing-disk-prototype не нужно. GLSL helper проверяется отдельным compile fixture tools/tests/shaders/analytic_disk_compile.frag через xmake validate-shaders в CI. Это не означает, что он уже подключён к production renderer.

Прототип остаётся не подключённым к runtime. Следующий реальный шаг — спроектировать production Vulkan GLSL 450 Scene Render shader и UBO/descriptor contract, подключить binary LUT loader и только затем интегрировать broken-ray/analytic disk path. Старый raymarch shader сохранить для A/B-сравнения.


## Native Vulkan X11 presenter verification — 2026-12-01

The clear-only Vulkan/Xlib frame-loop harness is running on Linux Mint 22.3 / Cinnamon / X11 with AMD Radeon RX 5600 XT (RADV NAVI10, Mesa 25.2.8), using the Vulkan 1.2 application path.

User-confirmed live tests:
- 30-second static-extent run with `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`: 1805 presented frames, 0 swapchain recreations, 0 Vulkan validation errors, 0 warnings.
- 60-second resize run with SyncVal enabled: 3583 presented frames, 2 swapchain recreations, final extent 1920×1080, 0 validation errors and 0 warnings.
- During the resize test the XRandR geometry event counter was 2, while the actual X11 ConfigureNotify counter was 1. The second recreation was triggered by `VK_SUBOPTIMAL_KHR`, not a second logged ConfigureNotify. Record these counters separately; do not describe them as two X11 resize events.

This verifies the current acquire/render/present path and the tested swapchain recreation path under Synchronization Validation. The harness is still a dark-purple clear-only presenter; it is not the final Scene Render/Post renderer and does not verify HDR targets or scene shaders.

The present-fence implementation is compiled in CI and has passed target-device static-extent SyncVal runs at 30 seconds and twice at 60 seconds. The earlier real-resize SyncVal test passed before this extension was added. The remaining extension-specific check is one resize/recreation run with present fences enabled; do not repeat the already-passed legacy resize test.


## Present-fence target verification — 2026-12-01 (updated)

Target device: AMD Radeon RX 5600 XT (RADV NAVI10), Linux Mint Cinnamon/X11. The harness explicitly printed `VK_EXT_swapchain_maintenance1 present fences enabled` and `[OK] VK_LAYER_KHRONOS_validation enabled`.

| Run | Duration | Presented frames | Swapchain recreations | X11 / RandR events | Validation errors / warnings |
|---|---:|---:|---:|---:|---:|
| Static A | 30 s | 1805 | 0 | 0 / 0 | 0 / 0 |
| Static B | 60 s | 3604 | 0 | 0 / 0 | 0 / 0 |
| Static C | 60 s | 3604 | 0 | 0 / 0 | 0 / 0 |

All runs passed. The 60-second runs exercised normal harness shutdown without printed present-fence or validation diagnostics. They did not change display mode; do not infer swapchain recreation from these results.

The previously completed pre-present-fence resize tests remain valid:
- Visual 60-second resize: 3587 presented frames, 2 recreations, 2 X11 resize events, 2 RandR events, final 1920×1080; user confirmed the purple frame stayed visible.
- 60-second resize with SyncVal on the previous image-reacquire path: 3583 presented frames, 2 recreations, 1 X11 resize event, 2 RandR events, final 1920×1080, 0 validation errors and 0 warnings.

The only combined scenario not yet exercised is a real resize/recreation with `VK_EXT_swapchain_maintenance1` present fences enabled. That single targeted case would validate the new present-fence wait/retirement path during replacement. It is not a reason to repeat the already-passed resize test on the old path.

The extension path is implemented as follows:
- Instance enables `VK_EXT_surface_maintenance1` with `VK_KHR_get_surface_capabilities2` when available.
- Device queries/enables `VK_EXT_swapchain_maintenance1` and `swapchainMaintenance1`.
- One present fence is associated with each swapchain image and attached through `VkSwapchainPresentFenceInfoEXT`.
- The fence is waited and reset before that image’s render-finished semaphore is reused.
- Before swapchain-dependent resources are retired, and during shutdown, outstanding present fences are waited separately from `vkDeviceWaitIdle`.

CI runs 30 (`8c6d820`), 31 (`430bd4d`) and 32 (`4597958`) passed. Commit `4597958` fixes two `-Wmultichar` shutdown-log newline diagnostics observed in the user’s compile-only output. The user's latest explicit pull log ended at `430bd4d`; the current integration branch is newer and should be pulled before future local verification.

Present-fence signal permits safe recycling/destruction of resources and semaphore payloads associated with the presentation operation. It does not guarantee that the image has completed physical scanout.

## Analytic prototype integration status — 2026-12-01

The prototype was merged into `integration/upstream-azpepoze-dbc43d6` by `58efff82d7360cab01fd3e86f5e2c1b7019f6707`. The helper and its compile fixture are present. CI's `xmake validate-shaders` compiles `tools/tests/shaders/analytic_disk_compile.frag` and validates its SPIR-V; this is a fixture check, not production Scene Render integration.

Still pending: production fragment shader, UBO/descriptor contract, binary LUT runtime loading, per-frame RGBA16F Scene Render targets, separate Post pass, target-GPU image A/B and per-pass timestamps.


## 2026-12-01 — Native LUT data path, stage 1: CPU decoding

The active integration branch is published. Previous notes that native source was available only in the user's local tree are historical and superseded; GitHub integration HEAD was verified at 8d1e70afa945bb88433710129db0fe86a874303d. The developer workstation's local HEAD and dirty state still require a fresh local check before running builds or editing in that clone.

PR #2 is based on a divergent history (99 commits ahead / 794 behind integration), so its changes are being selectively ported in work/native-lut-binary-loader rather than merged wholesale.

### Implemented on the feature branch

- Scene-compatible deflection defaults: M_eff=0.45 from fixed uLens=0.9; R_o=24; b_critical=3*sqrt(3)*M; b_max stays inside the observer local tangent impact domain.
- Correct finite-observer reference uses sin(alpha)=b*sqrt(1-2M/R_o)/R_o.
- Radial disk material LUT generation and strict version-1 Python decoders for GARG1DLT/GARG1DMT.
- Bounded Gaussian-coordinate quadrature and ordered node/transfer tests for both signs of vertical ray direction.
- GLSL helper coverage for material sampling, directional source correction and front-to-back transfer accumulation.
- Native C++20 CPU decoder, filesystem readers and malformed-file tests. Output structs are updated only after complete validation; no Vulkan resource is allocated in this stage.

### Validation gate

The feature branch CI must pass: Python discovery tests, the standalone C++20 reader test script, the Vulkan 1.2 helper fixture compile, SPIR-V validation, and the existing xmake/Xlib/Vulkan smoke compile checks. The C++ reader is also in the broad src/**.cpp xmake target and thus will be compiled by the main target when that target is built; the current workflow still does not build the complete main application.

### Next stage

1. Check Vulkan 1D image format/usage support and maxImageDimension1D on the selected physical device.
2. Upload both validated float32 payloads through staging buffers; define resource lifetime across two in-flight frames.
3. Add descriptors/samplers and a production Scene Render GLSL 450 entry point.
4. Add per-frame RGBA16F scene output and the separate post-processing pass.
5. Then run one target-machine image A/B and per-pass GPU timing session. Do not re-enable the old volume raymarch for disk thickness.

The native parser branch is a PR-only milestone until reviewed and merged into integration. No result from this feature branch should be described as merged or GPU-validated before that happens.


## 2026-12-01 — Native LUT data path, stage 2: Vulkan 1D image upload

### Implemented on work/native-lut-binary-loader

- VulkanLutTextures owns the immutable deflection/material images, views and shared sampler.
- It queries optimal-tiling feature flags and 1D image-format limits for R32_SFLOAT and R32G32B32A32_SFLOAT with sampled + transfer-destination usage.
- Float32 samples are copied through host-visible staging buffers to device-local 1D images. Non-coherent staging allocations are explicitly flushed.
- A one-time graphics command buffer records UNDEFINED -> TRANSFER_DST_OPTIMAL, copies both images, then transitions to SHADER_READ_ONLY_OPTIMAL for fragment reads. An upload fence is waited before staging destruction.
- The frame-loop smoke target now constructs small synthetic LUT payloads, initializes VulkanLutTextures, then runs the existing clear-only presenter. This does not yet sample the images with a shader.

### Verification

GitHub Actions run #45 passed, including:
- standalone Vulkan LUT uploader C++20 compile with -Wall -Wextra -Wpedantic -Werror;
- frame-loop harness compile/link with the uploader included;
- previous parser, Python, shader/SPIR-V, Xlib and Vulkan smoke compile checks.

Target-device upload acceptance passed: 10 seconds on RX 5600 XT, 16 texels uploaded in each 1D format, 604 presented frames, 0 swapchain recreations, 0 Synchronization Validation errors and 0 warnings. The smoke used synthetic arrays and a clear-only presenter; it did not yet bind or sample descriptors. The complete application target remains unbuilt in CI.

### After target upload acceptance

1. The feature branch now defines a fixed 80-byte std140 SceneRenderUniforms ABI (five vec4 groups) and descriptor set 0: binding 0 per-frame UBO, binding 1 deflection sampler1D, binding 2 disk-material sampler1D.
2. VulkanSceneDescriptors owns two descriptor sets and two persistently mapped UBOs, matching the presenter's two frame slots. updateUniforms must run only after the corresponding frame fence is signaled; non-coherent memory is flushed.
3. A descriptor-probe GLSL fixture includes the shared UBO contract and calls the analytic LUT helpers. CI must compile/validate both stages; the frame-loop smoke now creates the descriptors and writes both slots.
4. After CI and target-device descriptor validation, add a diagnostic pipeline that actually samples both textures. Then build per-frame RGBA16F Scene Render outputs and the separate Post pass, with resource lifetime tied to the same frame slot.
5. Capture target-GPU scene images and collect per-pass timestamps only after the production renderer is executing.

Do not treat CI compilation as GPU validation. Do not merge this draft PR before the target upload result and review.


## 2026-12-01 — Native Scene Render descriptor contract (stage 3)

### New files on work/native-lut-binary-loader

- src/app/graphics/vulkan/scene_render_ubo.h: `alignas(16)` C++ structure, five vec4-equivalent fields, 80 bytes total, static assertions for all std140 offsets.
- src/app/graphics/vulkan/scene_render_ubo.glsl: matching GLSL block at set=0, binding=0.
- src/app/graphics/vulkan/vulkan_scene_descriptors.h/.cpp: two descriptor sets (one per frame slot), per-slot UBO buffer/memory/mapping, shared descriptor-set layout, and combined-image-sampler bindings for the two LUT views.
- tools/tests/shaders/scene_render_descriptor_probe.vert/.frag: compile-time probe to keep GLSL UBO layout and sampler binding contract aligned with C++.
- Frame-loop smoke now creates both LUT textures, constructs descriptor sets, writes finite test uniform blocks for both slots, then executes its clear-only presenter.

### Resource/update rules

- Destroy descriptor sets/pool and their UBO buffers before destroying the LUT image views/sampler; destroy pipeline layouts before descriptor-set layouts when a pipeline owner is added.
- Descriptor set 0 binding 0 references a distinct UBO for each of the two in-flight frame slots. Binding 1 is the R32_SFLOAT deflection sampler1D; binding 2 is the RGBA32F disk material sampler1D.
- Update a UBO only after the matching frame-slot fence has signaled. Non-coherent host-visible memory is flushed before submission.
- This is a fixed scene-specific layout, not a generic material system. At the time this historical checkpoint was recorded, descriptor allocation/updates had not yet been run on the target GPU or consumed by a graphics pipeline; later diagnostic Scene→HDR→Post and timestamp runs superseded that status.

### Next validation and renderer steps

1. Pass CI C++ compile/link and GLSL/SPIR-V checks for the new descriptor code/probe shader.
2. Run the updated frame-loop smoke on RX 5600 XT with Synchronization Validation; require descriptor creation/update, the two image uploads, zero errors/warnings and clean shutdown.
3. Add a temporary diagnostic graphics pipeline that consumes this exact set layout and samples both LUTs. Keep it as a probe, not the production visual implementation.
4. Create per-frame linear RGBA16F Scene Render targets and a separate Post pass; sample the matching frame slot and preserve the two-pass invariant.
5. Implement the actual analytic lensing/disk Scene Render shader, then compare screenshots against the legacy visual reference. Do not revive the volume raymarch for disk thickness.


## 2026-12-01 — Native Vulkan benchmark harness

### Implemented on the draft feature branch

- Scene Render target scale is configurable (1–100%) and defaults to the existing 55% diagnostic setting.
- The presenter supports four timestamp queries per frame slot: Scene start/end and Post start/end. It reads a slot only after its frame fence signals, handles the queue family's timestamp-valid bit mask/wrap, and converts ticks using timestampPeriod.
- The Scene probe accepts real GARG1DLT/GARG1DMT binary LUT paths, validates their scene metadata against the benchmark contract, and writes per-frame Scene/Post timing CSV.
- Added two Post comparison shaders: minimal one-sample tone-map and a synthetic spatial27 workload (3 chromatic + 8 glow + 16 anamorphic texture samples).
- Added a one-command runner, editable benchmark profile, and Python summary generator. The default matrix is 55/65/70/75/80/100% Scene × minimal/spatial27 Post × 10 seconds, with 120 warm-up frames discarded and CSV/JSON/Markdown output.

### Important limitations

- The Scene pass is the current analytic diagnostic shader, not the final integrated wallpaper renderer.
- The spatial27 Post shader is a synthetic fixed-cost profile, not the final Post port.
- The default LUT profile is a faster benchmark-quality generation profile; production LUT defaults are available through --lut-profile production.
- The runner does not build the complete linux-wallpaperengine application target and does not claim visual acceptance.
- A live benchmark run opens a temporary window over the selected XRandR output. The runner prompts before starting.

### Next validation

1. Pull the current branch and run bash tools/run_vulkan_benchmarks.sh --test-only.
2. Run the default GPU sweep on the RX 5600 XT with Synchronization Validation enabled; confirm timestamp support, non-empty samples and zero validation warnings/errors.
3. Repeat with at least three repetitions before choosing the default Scene scale.
4. Save the Markdown/CSV report and compare deterministic images before making resolution or precision decisions.


## 2026-12-01 — Visual A/B: captured-ray disk cutout

### Confirmed source discrepancy

- Legacy `raymarch.frag` accumulates the disk into `col` before capture. The `captured` flag prevents only background and the two artistic ring terms from being added after the loop; it does not erase near-side radiance already accumulated.
- The analytic Scene shader had returned immediately for `impact <= bCritical`, before its ray-status classifier and disk quadrature. This made the capture disk a hard opaque cut through any foreground disk contribution.
- The legacy Post has a luminance-aware radial shadow mask; the current diagnostic Post is still tone-map-only. That is a second, separate visual gap.

### Bounded correction

Captured status now integrates the incoming straight ray segment only up to the Euclidean closest point, using the existing radial material LUT, annulus intersections, bounded Gaussian quadrature and Beer–Lambert transfer. It does not sample the background, create an outgoing leg, add the photon-ring accent, or reintroduce gravitational/disk-volume raymarching. This is a near-side approximation; a captured geodesic's actual post-turn path and multiple disk-plane crossings are not represented by the total-deflection LUT.

### Acceptance gate

1. Pass source-level regression tests and production GLSL/SPIR-V validation.
2. Repeat the real GARG1DLT/GARG1DMT Scene probe on RX 5600 XT with fixed camera/phase and capture only the probe window.
3. Confirm that near-side disk emission is no longer abruptly cut by the shadow, while pixels with no disk contribution remain black and no background leaks into captured rays.
4. Compare the central strip against the legacy capture. If it remains incomplete, evaluate a separately bounded captured-ray disk-crossing approximation; do not restore the old gravitational or volumetric raymarch.
5. Port the legacy luminance-aware shadow mask and enabled Post effects as a separate follow-up after the Scene compositing correction is visually validated.


## 2026-12-01 — Legacy photon-ring coordinate mapping

The prior analytic accent incorrectly treated a physical closest-radius value (`minR)) as a multiplicative impact-parameter scale. Legacy Scene uses two radius-space Gaussians centered at 1.45 and 1.28. In the matched Schwarzschild model, the outer turning point is recovered from impact parameter by solving `r^3 - b^2 r + 2M b^2 = 0`:

`r_turn = (2b/√3) cos((1/3) acos(-bCritical/b))`, for `b >= bCritical`.

The analytic shader now evaluates both legacy radius-space profiles after this inversion and only on escaping/lensed rays, matching the legacy captured-ray gate. The Python reference test checks `r_turn=3M` at the critical impact and round-trips the old `r=1.45` ring center. This removes the dimensional mismatch; visual intensity/width remains subject to GPU A/B.


## 2026-12-01 — Captured-ray compositing and ring-coordinate correction: CI passed

Code HEAD `37b56cb0a5f62eed725e7365a5a2a2c0619a2d5b` passed GitHub Actions run [#46720572781](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46720572781). Static analysis, Python reference tests, native C++ LUT reader/uploader compile, analytic GLSL and production Scene SPIR-V validation, descriptor/helper fixtures, Xlib/Vulkan smoke builds, HDR target extent, and Scene→HDR→Post probe build all succeeded.

The visual source audit produced two corrections:

1. Captured rays now retain the incoming near-side disk radiance integrated up to the Euclidean closest point. They still receive no background, outgoing ray or artificial photon-ring contribution. This restores the legacy compositing rule without reviving the gravitational or disk-volume raymarch.
2. The two legacy ring Gaussians were defined in physical closest radius, not impact-parameter space. The analytic shader now uses the closed-form Schwarzschild impact-to-outer-turning-radius mapping before evaluating those profiles.

**Still pending:** run the updated real-LUT probe on RX 5600 XT and compare a deterministic capture against the legacy reference. The Post diagnostic remains a simple tone mapper, not the complete legacy Post shader. Do not close the visual acceptance gate or merge PR #5 based on CI alone.


## 2026-12-01 — Lower front/back ring merge: source-derived diagnosis

The user's cropped capture shows the upper/back arc separated but the lower bright structures blending into a broad cyan-violet bridge. The uploaded image is in a separate repository and does not encode the code SHA that rendered it.

The strongest measurable scene-shape difference is disk thickness: legacy `diskSample()` samples the `y=0` crossing, while its volume branch is disabled at the default `uThick=0.01` because the guard is strict `>0.01`. The analytic disk uses a Gaussian volume with `H(r)=0.10+0.035r`, yielding FWHM approximately 0.284–0.673 scene units across radii 2.9–10.8. This preserves normal-incidence integrated opacity through LUT calibration but not the same edge-on image shape.

The second likely cause is the two-segment broken-ray approximation: although disk intervals and transmittance are correctly ordered, a single Euclidean closest-point turn does not recover the true curved orbit and disk-crossing positions near the photon sphere. The artistic ring Gaussians may further fill the gap; their exact Schwarzschild turning-radius mapping is not guaranteed to reproduce the legacy ODE's `minR`.

Next GPU A/B must isolate, in order: (1) current versus thinner Gaussian H with LUT metadata and shader call-site changed consistently; (2) ring accents disabled/enabled at fixed H; (3) lower-pixel intersection/path comparison if the merge persists. Keep camera/phase/scale/Post fixed. Do not restore the old gravitational or disk-volume raymarch.


## Controlled GPU A/B profile controls — 2026-12-01

The diagnostic Scene probe now accepts compile-time environment controls while preserving exact defaults:
- `GARG_DISK_HEIGHT_BASE` (default 0.10)
- `GARG_DISK_HEIGHT_SLOPE` (default 0.035)
- `GARG_ENABLE_ARTISTIC_RINGS` (default 1)

The shader receives the height macros at GLSL compile time. The probe executable receives the same height values and rejects a GARG1DMT file whose `height_base/height_slope` metadata does not match, preventing a false A/B where the material LUT was generated for one Gaussian height but the shader integrates another. Ring enable is a shader-only compile-time switch. The production/default image is unchanged when variables are unset.

For a controlled 25%-height profile, generate a matching material LUT:
```bash
python3 tools/generate_disk_material_lut.py \
  --output /tmp/garg1dmt-thin.g1d \
  --height-base 0.025 --height-slope 0.00875
```

With the same fixed deflection LUT, run three captures at identical camera/phase/scale/Post settings:
1. Baseline: no profile environment variables, existing default `/tmp/garg1dmt.g1d`.
2. Ring isolation: `GARG_ENABLE_ARTISTIC_RINGS=0`, same default material LUT.
3. Thin-disk isolation: `GARG_DISK_HEIGHT_BASE=0.025 GARG_DISK_HEIGHT_SLOPE=0.00875`, use `/tmp/garg1dmt-thin.g1d`.

Example live run:
```bash
GARG_DISK_HEIGHT_BASE=0.025 \
GARG_DISK_HEIGHT_SLOPE=0.00875 \
GARG_ENABLE_ARTISTIC_RINGS=1 \
bash tools/test_vulkan_scene_probe.sh \
  --seconds 20 --output HDMI-A-0 --scene-scale 100 \
  --deflection-lut /tmp/garg1dlt.g1d \
  --material-lut /tmp/garg1dmt-thin.g1d
```

This changes neither the deflection LUT nor the broken-ray path. Compare the lower-arc dark gap and bridge width. If thin H removes the merge, thickness is implicated. If ring-off removes it, the artistic halo is implicated. If neither changes it materially, proceed to lower-pixel intersection/path diagnostics; the two-segment orbit approximation becomes the leading candidate. The original gravitational/disk-volume raymarch remains disallowed.


## Verification — controlled disk/ring A/B tooling — 2026-12-01

Code-bearing HEAD `54de47e1a4a103c6357b746c738b54e89ffac36e` passed GitHub Actions run [#46726994140](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46726994140). The run passed static analysis, Python reference tests (including the new diagnostic-profile source test), C++ LUT reader, Vulkan LUT uploader compile, analytic GLSL and production Scene SPIR-V validation, descriptor/helper fixtures, native Xlib/Vulkan smoke builds, HDR extent, and the complete Scene→HDR→Post probe build.

The diagnostic shell runner now has one clean setup/compile/run sequence. It accepts `GARG_DISK_HEIGHT_BASE`, `GARG_DISK_HEIGHT_SLOPE`, and `GARG_ENABLE_ARTISTIC_RINGS`; all three Scene integrator callsites use the same height macros. The C++ probe checks the GARG1DMT header height against the same CLI values, and its synthetic smoke profile follows them too. Defaults remain H=0.10+0.035r with ring accents on. This is build/test verification only: no new RX 5600 XT A/B image has been captured yet.
