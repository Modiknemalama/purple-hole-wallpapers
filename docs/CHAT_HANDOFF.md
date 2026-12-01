## CURRENT SOURCE OF TRUTH — 2026-12-01 — CPU trajectory comparison

### GitHub state
- Feature branch: \`work/native-lut-binary-loader\`.
- PR [#5](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/5) remains open, Draft, and unmerged. Do not merge without explicit user approval.
- Code/test additions: \`tools/compare_ray_trajectories.py\` and \`tools/tests/test_trajectory_comparison.py\`. The current PR workflow already runs \`python3 -m unittest discover -s tools/tests -v\`; no workflow YAML change is needed.
- Detailed audit: [docs/RAY_TRAJECTORY_COMPARISON.md](RAY_TRAJECTORY_COMPARISON.md). Plan checkpoint: [docs/DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md).
- Code/test commit before the documentation updates: \`7dfe3f3a6db50370b01426b3b22238fe8eeeb32d\`. Documentation audit commit: \`36fd48cd0594eead7e2d8a6bad45a3bf721e3b93\`. Recheck the live branch ref for the latest tip after the handoff commit.

### CPU model and measured findings
- The CPU legacy model reads the committed preset values from \`scene/materials/singularity/raymarch.json\`: camera (19.8, 3.84, -13.57), \`uLens=0.9\`, \`uSteps=80\`, \`uThick=0.01\`, \`uDiskOut=10.8\`.
- It mirrors the old shader's variable dt, acceleration, semi-implicit \`v += acc*dt; p += v*dt;\` order, capture/escape tests and interpolated \`y=0\) plane crossings. It preserves step-limit outcomes. The active legacy disk is a plane crossing because \`uThick=0.01\` does not satisfy the old \`uThick > 0.01\` volume-branch guard.
- The analytic model mirrors \`gargBuildBrokenRay()\` with the exact generator deflection evaluated directly (to isolate geometry from float32 texture interpolation), its Euclidean closest point, one direction rotation and one outgoing straight segment.
- At UV (0.620, 0.440), legacy disk-plane radii are 7.2601 / 10.6030; broken-ray radii are 7.2886 / 7.2655. The far crossing error is 3.3375 units.
- At UV (0.625, 0.425), legacy radii are 8.6471 / 10.1266; broken-ray radii are 8.6665 / 7.2731.
- At UV (0.610, 0.550), legacy crosses the disk annulus at r=3.9341 while the broken ray misses the annulus mid-plane crossing.
- In the first case, legacy \`minR=3.0082\`, Schwarzschild turning radius=3.0470, and the analytic Euclidean bend radius=3.5620.
- Weak-field rays that escape within the old 80-step budget have total bend-angle differences below about 0.02 rad in this sample set. This isolates the defect to intermediate trajectory shape / pericenter position rather than only the total asymptotic bend.
- The near-critical sample (0.630, 0.500) is above the metric critical impact, but the original visual shader reaches its 80-step cap before checking escape. Do not relabel this old result as captured.

### Interpretation and next task
The current one-angle-per-impact LUT can reproduce total deflection but does not encode the radial progression along the orbit. A single Euclidean closest-point bend therefore puts the far-side disk-plane crossing at the wrong radius or misses it. This matches the persistent broad near/far bridge in the A/B captures.

Next: design a bounded CPU trajectory profile \(r(b,\phi)\) (or equivalent), including finite-observer and near-critical behavior. Validate its interpolation/convergence against both the original 80-step visual algorithm and a higher-resolution CPU reference; separate the old shader's step-size error from the target metric. Only after error bounds exist should the GPU consume a compact trajectory lookup. Do not restore the full per-pixel gravitational ODE loop or the old disk-volume march.

### Verification status
- Code/test commit 248d294b33bb63c09e40b162dc667b7ef20c7ba3 passed GitHub Actions run [#46735957737](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46735957737). The job completed successfully with all 39 workflow steps green.
- The Python reference step ran 62 tests in 11.501 seconds; all passed. This includes the six-ray legacy ODE vs analytic broken-ray CPU replay and its source/trajectory regressions.
- Native C++ LUT reader, Vulkan LUT uploader, analytic/production GLSL and SPIR-V, descriptors/helpers, Xlib/Vulkan smoke tests, HDR extent and Scene→HDR→Post probe also passed.
- CPU uses Python double precision and evaluates the analytic generator function directly; it is not bit-identical GPU float arithmetic and does not include GARG1DLT texture interpolation in the trajectory comparison. Existing LUT tests cover interpolation separately.
- The diagnostic Vulkan Scene→HDR→Post path is still not integrated into the main app; src/app/main.cpp uses upstream Sokol/Slang. CI does not build the complete main application, and no new RX 5600 XT screenshot has been accepted. PR #5 remains Draft.

> Historical sections below retain their original dated context and are superseded by this current checkpoint.

---

# CHAT HANDOFF — Purple Hole Wallpapers

## CURRENT SOURCE OF TRUTH — 2026-12-01 — background lensing + active starfield verification (HEAD c152686)

### GitHub state
- Feature branch: `work/native-lut-binary-loader`, current HEAD `c1526861b81e74685083cf8880c34eafbd4cebfc`.
- PR [#5](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/5) is open, Draft, and not merged. Do not merge without explicit user approval.
- Current-head Actions run [#46711153767](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46711153767) completed with `success` on this exact HEAD. The job passed Python reference tests, C++ LUT reader, Vulkan LUT uploader, production Scene shader compile + SPIR-V validation, Xlib/Vulkan harness builds, HDR extent test and the two-pass Scene→Post probe build. It still does not build or launch the complete main application.
- Default `main` is an older docs/scene-preparation line; imported application source is on integration and the PR feature branch.

### Latest source update — background lensing + active starfield

- Background-lensing/starfield code is present at `4cac572a7bd3a3a07c7bf12c2e2b12aed84ff533`; current branch HEAD after documentation updates is `c1526861b81e74685083cf8880c34eafbd4cebfc`. PR #5 remains Open/Draft and is not merged.
- `analytic_disk.glsl`: added `gargSelectBackgroundDirection()`. Lensed status 1 selects `outgoingDirection`; direct status 0 keeps `rayDirection`. Captured rays return before background evaluation.
- `scene_analytic.frag`: the background samples the selected direction and now ports the active legacy starfield: original 7.3 seed, four grid scales, cluster boosts, star tint/twinkle and bright-star spikes. The legacy nebula and atmosphere remain omitted because the checked-in material disables them (`uNebula=0`, `uAtmo=0`).
- Added `tools/tests/test_background_lensing.py` for positive bend sign, direct-ray fallback, source routing and starfield callsite. Updated the helper compile fixture. CI now has a compile + SPIR-V validation step for the production `scene_analytic.frag`.
- Updated `docs/ANALYTIC_LENSING_COORDINATE_AUDIT.md`, `docs/LEGACY_SCENE_VISUAL_AUDIT.md`, `docs/DEVELOPMENT_PLAN.md`, `docs/VULKAN_BENCHMARKS.md` and `AGENTS.md`.
- **Verification boundary (updated 2026-12-01):** user fast-forwarded the local branch from `fe5a037` to `c152686`. The four tests in `tools/tests/test_background_lensing.py` passed locally; `scene_analytic.frag` compiled with `glslangValidator -V --target-env vulkan1.2` and passed `spirv-val`. GitHub Actions run #46711153767 also passed on the exact HEAD. No target-GPU visual capture or screenshot A/B has been made yet.
- The previous RX 5600 XT Scene timings were collected before the active starfield port; they do not measure the current shader's background cost and need a repeat after validation.

### Implemented
- Native Xlib/XRandR and Vulkan 1.2 context, swapchain presenter, frame slots and synchronization test harnesses.
- Strict Python/C++20 GARG1DLT/GARG1DMT readers; Vulkan 1D uploads.
- Fixed 80-byte Scene UBO ABI, per-frame Scene descriptors, HDR RGBA16F targets and matching Post descriptors.
- Optional diagnostic Scene→HDR→Post path in `VulkanPresenter`; same-frame-slot HDR sampling is exercised by `tests/vulkan_scene_probe_smoke.cpp`.
- Analytic Scene fragment shader with 1D-LUT broken-ray approximation and ordered Gaussian-coordinate disk integration.
- Fence-safe per-frame Scene/Post GPU timestamp queries and a benchmark runner with CSV/JSON/Markdown summaries.

### Target-GPU evidence
Machine: AMD Radeon RX 5600 XT (RADV NAVI10), HDMI-A-0, 1920×1080.

- Full sweep: 12/12 variants passed (Scene 55/65/70/75/80/100% × Post minimal/spatial27), 10 seconds each; 64 timestamp-valid bits, 10 ns period, 484–485 post-warm-up samples per variant.
- Focused retest: 9/9 variants passed (65/70/75% × minimal Post × 3 repeats × 20 seconds); 3254–3255 post-warm-up samples per scale.
- Focused retest medians: Scene 1.0487 / 1.1945 / 1.4203 ms; Post 0.1284 / 0.1323 / 0.1430 ms; combined P95 1.2020 / 1.3458 / 1.5891 ms for 65/70/75%.
- The first 70% minimal-Post reading of 0.6872 ms did not reproduce; three repetitions measured 0.1323 ms.
- Sync Validation is confirmed by the harness validation config, instance enablement of `VK_LAYER_KHRONOS_validation`, the `VK_LAYER_ENABLES` invocation, and the 1.3.275 layer listed in both `system_info.txt` files. All 21 variants reported 0 errors and 0 warnings.
- The timestamp harness generates GARG1DLT/GARG1DMT benchmark files and passes them through native readers/uploader. This confirms diagnostic benchmark-profile file loading, not production asset packaging or main-app startup.

Full data: [docs/VULKAN_BENCHMARKS.md](VULKAN_BENCHMARKS.md). Analytic limitations: [docs/ANALYTIC_DISK_INTEGRATION_AUDIT.md](ANALYTIC_DISK_INTEGRATION_AUDIT.md).

Legacy visual comparison: [docs/LEGACY_SCENE_VISUAL_AUDIT.md](LEGACY_SCENE_VISUAL_AUDIT.md). Important source finding: legacy `uThick=0.01` leaves its `uThick > 0.01` volume-march branch disabled. The active old disk uses a plane-crossing sample; preserve only the desired visual details around the new analytic core. The old fragment shader is deterministic ray/ODE integration, not stochastic path tracing.

### Not complete
- `src/app/main.cpp` still uses upstream Sokol App/GFX and runtime Slang. Native Vulkan helpers and diagnostic Scene/Post pipelines are not attached to the main application lifecycle.
- CI and the benchmark runner do not build or launch the complete wallpaper executable.
- Background direction selection and the active legacy starfield are wired into the production analytic Scene shader; default-disabled nebula/atmosphere remain omitted. Current-head CI and local math/shader checks passed. RX 5600 XT visual verification remains pending.
- The closest-point broken-ray bend is an approximation, not a full Schwarzschild geodesic.
- GPU/CPU numerical equivalence for the actual GLSL quadrature and adversarial ray convergence remain unverified.
- No deterministic screenshot A/B or visual acceptance has been completed. Smooth core detail layers are incomplete.
- No production LUT assets are committed or loaded by main-app startup; benchmark-profile files are only used by the diagnostic runner.
- Sokol/Slang/audio and universal upstream features have not been removed. Full callgraph audit and app lifecycle migration remain open.

### Next order
1. Run the native Scene→HDR→Post probe on RX 5600 XT with real GARG1DLT/GARG1DMT assets and fixed camera/phase; verify the bent starfield orientation and displacement. The source regression, local production shader compile/SPIR-V validation and current-head CI are complete.
2. Capture deterministic analytic-core and legacy-reference images at identical camera/phase/output/color settings. Review shadow, disk silhouette, far-side crossing and photon-ring before accepting the smooth core or selecting Scene scale.
3. Compare actual GPU quadrature against the CPU reference on adversarial rays; document error budget and shader node bounds.
4. Repeat Scene GPU timings because the existing RX 5600 XT timings predate the active starfield port.
5. Only after the smooth analytic core passes visual A/B, restore active disk details as separate bounded overlays (arcs, cyan highlights, meteors, dust/embers) and compare each independently.
6. Integrate Xlib/Vulkan owners, production LUT asset path and typed SceneState into the main application lifecycle.
7. Add a complete main-target build/run CI gate; prune Sokol/Slang/audio only after callsite/build proof.

### Local checkout state
The user confirmed `git status --short --branch` showed only `## work/native-lut-binary-loader...origin/work/native-lut-binary-loader` before fetch (no modified/untracked files). `git pull --ff-only origin work/native-lut-binary-loader` fast-forwarded the branch from `fe5a037` to `c152686`. The local regression and direct shader compile/SPIR-V validation then passed. Recheck `git status --short --branch` before making further local edits.

> Dated checkpoint sections below are chronological history. Their old “next steps” and pending statements describe the state at that time and are superseded by this current snapshot.

## Historical checkpoint — 2026-12-01 — first full GPU timestamp sweep

### Последний результат на целевом GPU

Пользователь выполнил:

```bash
VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT bash tools/run_vulkan_benchmarks.sh --skip-tests
```

- Целевая карта: AMD Radeon RX 5600 XT (RADV NAVI10), HDMI-A-0, 1920×1080.
- Все 12 вариантов прошли: Scene 55/65/70/75/80/100% × Post `minimal`/`spatial27`.
- Два HDR `RGBA16F` frame-slot target создавались при каждом варианте.
- GPU timestamps: enabled, valid bits=64, period=10 ns; 604–605 presented frames на прогон.
- После отсечения первых 120 кадров сводка содержит 484–485 samples на вариант.
- Каждый вариант сообщает 0 Vulkan validation errors и 0 warnings. **SyncVal activation confirmed:** `tests/vulkan_scene_probe_smoke.cpp` sets `enable_validation = true`; `VulkanContext::createInstance()` adds `VK_LAYER_KHRONOS_validation` to `VkInstanceCreateInfo` when enumerated; both `system_info.txt` files show installed layer version 1.3.275. The command set `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`, supported by this layer version. These were confirmed Synchronization Validation runs.

### Итоги замеров

| Scale | Post | Samples | Scene median ms | Post median ms | Combined P95 ms |
|---:|---|---:|---:|---:|---:|
| 55% | minimal | 485 | 0.9903 | 0.1241 | 1.1379 |
| 55% | spatial27 | 484 | 0.9918 | 0.8815 | 1.8955 |
| 65% | minimal | 485 | 1.0570 | 0.1287 | 1.8260 |
| 65% | spatial27 | 485 | 1.1227 | 1.1521 | 2.3343 |
| 70% | minimal | 485 | 1.2964 | 0.6872 | 2.3147 |
| 70% | spatial27 | 485 | 1.2868 | 0.9031 | 2.7776 |
| 75% | minimal | 485 | 1.4322 | 0.1439 | 2.2680 |
| 75% | spatial27 | 485 | 1.4300 | 0.9496 | 2.8240 |
| 80% | minimal | 485 | 1.5645 | 0.1429 | 1.7297 |
| 80% | spatial27 | 485 | 1.5668 | 0.9765 | 2.9821 |
| 100% | minimal | 485 | 2.2292 | 0.1441 | 2.4280 |
| 100% | spatial27 | 484 | 2.2235 | 0.8108 | 3.4340 |

Scene median: 0.9903 ms (55%) → 2.2292 ms (100%). `spatial27` Post: 0.8108–1.1521 ms median. Для `minimal` Post пять запусков дали 0.124–0.144 ms, но вариант 70% — 0.6872 ms. Пока это единичный выброс; один repeat на комбинацию недостаточен. 80% (~1.56 ms Scene) — кандидат, не выбранный default.

Результаты измеряют только GPU интервалы текущего диагностического Scene shader и synthetic Post workloads. Они не подтверждают визуальное качество, финальную стоимость production Post, работу полного приложения или compositor/scanout latency. FIFO frame count — не uncapped FPS.

### GitHub / PR state

- Репозиторий: `Modiknemalama/purple-hole-wallpapers`.
- PR #5: открыт, Draft; base `integration/upstream-azpepoze-dbc43d6`, head `work/native-lut-binary-loader`. Не мержить без согласия пользователя.
- При последней проверке remote branch head: `3218c7883e51b1287d05c7f3be1708e279e202c9` (`Run xmake shader task with correct CLI syntax`).
- GitHub Actions run [#46692855091](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46692855091) на этом commit завершился `success`.
- Пользовательский benchmark output не содержит manifest contents или `git rev-parse HEAD`; чтобы точно привязать эти GPU measurements к SHA, проверь `benchmark_manifest.txt` в result directory. Не предполагай local clean state.

### Следующие шаги

1. Повторить сравнение минимум с 3 повторами и проверить нестабильность `minimal` Post на 70%.
2. Посмотреть `system_info.txt` и run logs первого result directory на предмет явной активации validation layer.
3. Снять детерминированные кадры и сравнить 55/75/80/100% по резкости тонких структур; затем выбрать default Scene scale.
4. Продолжить background lens mapping, numerical validation и интеграцию реальных LUT/typed SceneState в приложение.
5. Сохранить PR #5 Draft и не трогать integration branch до отдельного решения пользователя.

## Historical checkpoint — 2026-12-01 — focused Scene/Post timestamp retest

### Последний результат на целевом GPU

Пользователь выполнил focused 3-repeat benchmark на AMD Radeon RX 5600 XT (RADV NAVI10), HDMI-A-0, 1920×1080:

```bash
VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT \
bash tools/run_vulkan_benchmarks.sh --skip-tests \
  --scales "65 70 75" \
  --post-modes minimal \
  --seconds 20 \
  --repeats 3
```

- Result directory: `/tmp/gargantua-vulkan-bench-20261201-194428`.
- 9/9 вариантов прошли; каждый отчитал 0 Vulkan validation errors и 0 warnings.
- GPU timestamps: enabled, valid bits=64, timestamp period=10 ns.
- Каждый run: 1204–1205 presented frames и столько же timestamp records. После warm-up discard 120 кадров — 3254–3255 samples на scale по трём повторениям.
- SyncVal activation is confirmed by the harness source path (`enable_validation = true`, with the enumerated layer added to instance creation) and the layer version 1.3.275 listed in `system_info.txt`. The environment variable requested Synchronization Validation; all 9 runs reported 0 errors / warnings.

### Retest summary

| Scale | Samples | Scene median ms | Post minimal median ms | Combined P95 ms |
|---:|---:|---:|---:|---:|
| 65% | 3254 | 1.0487 | 0.1284 | 1.2020 |
| 70% | 3255 | 1.1945 | 0.1323 | 1.3458 |
| 75% | 3254 | 1.4203 | 0.1430 | 1.5891 |

Первое измерение на 70% / minimal Post было 0.6872 ms, но три повторения дали 0.1323 ms. Исходная аномалия не воспроизвелась; считать её устойчивой стоимостью 70% нельзя. Scene time растёт примерно пропорционально числу пикселей, а Post minimal почти постоянен, потому что работает на полном output extent.

Это три повтора для трёх Scene scales и одного Post profile, а не для полной 12-вариантной матрицы. Визуальный acceptance и выбор default scale остаются впереди.

### Первый полный sweep

- Result directory: `/tmp/gargantua-vulkan-bench-20261201-193531`.
- 12/12 variants прошли: Scene 55/65/70/75/80/100% × Post minimal/spatial27, один repeat.
- Scene median: 0.9903 ms при 55% → 2.2292 ms при 100%.
- Synthetic spatial27 Post median: 0.8108–1.1521 ms.
- Первоначальный 70% / minimal Post spike 0.6872 ms опровергнут targeted retest выше.
- Полная таблица обоих прогонов: `docs/VULKAN_BENCHMARKS.md`.

### GitHub / PR state

- PR #5 открыт и остаётся Draft; base `integration/upstream-azpepoze-dbc43d6`, head branch `work/native-lut-binary-loader`. Не мержить без согласия пользователя.
- Remote HEAD на последней проверке: `5f2ce0e302916ca40708b0481d6300bbff1f9e42`.
- Actions run [#46694379148](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46694379148) на этом HEAD завершился `success`.
- Новый пользовательский benchmark output не включает manifest contents или `git rev-parse HEAD`; проверь `benchmark_manifest.txt` в последнем result dir, если нужна точная привязка замера к commit.

### Следующие действия

1. Проверить явную активацию `VK_LAYER_KHRONOS_validation` в обоих result directories.
2. Получить deterministic image captures и A/B сравнение тонкого диска/дуг/photon ring при нескольких Scene scales; не утверждать visual quality по timing harness.
3. Продолжить background lens mapping и numerical GPU/CPU validation.
4. Интегрировать native Scene/Post и production LUT path в main app lifecycle только после diagnostic acceptance.
5. Сохранить PR #5 Draft и не менять integration branch.

## Earlier checkpoint — 2026-12-01 — RX 5600 XT two-pass smoke and GPU activity sample (before timestamp benchmark)

### Latest target run and device-activity sample — 2026-12-01

The user completed the 30-second live two-pass analytic Scene → HDR → Post probe and a concurrent amdgpu_top sample on the RX 5600 XT.

- Command: `bash tools/test_vulkan_scene_probe.sh --seconds 30 --output HDMI-A-0`.
- The harness compiled and SPIR-V-validated the Scene and Post shaders, then executed `scene_analytic.frag` through the native two-pass diagnostic path.
- Two per-frame `RGBA16F` HDR targets were created at 1056×594 (55% of 1920×1080); Post sampled the matching frame-slot target. Swapchain: `B8G8R8A8_UNORM`, FIFO.
- Result: 1805 presents in 30 seconds (~60.17 FPS), 0 swapchain recreations, 0 X11 resize events, 0 Vulkan validation errors, 0 warnings, process exit code 0.
- Concurrent monitor: `amdgpu_top --json -s 500 -n 72`, aggregated in memory and printed as a summary only. GFX: average 6%, P95 12%, maximum 13%. Memory: average 1.8%, P95 3%, maximum 4%. All 72 samples were parsed.
- The monitor ran for about 36 seconds while the live test ran for 30 seconds. It began before the test command and remained active after the test; therefore its statistics include compile/startup and some idle tail, and are not an isolated 30-second test-only window.
- These are device-global activity counters, not per-process attribution, GPU execution times, or separate Scene/Post timings. They do not directly reconcile the approximately 20% figure seen in the desktop task manager; the tools may report different engines or sampling windows.
- No GPU timestamp queries exist in this probe yet. The 60 Hz FIFO frame count is pacing evidence, not a throughput benchmark.

### Remote review state

- Active development PR: [#5 — add analytic LUT data and native Vulkan upload](https://github.com/Modiknemalama/purple-hole-wallpapers/pull/5).
- Base: `integration/upstream-azpepoze-dbc43d6`; feature branch: `work/native-lut-binary-loader`.
- PR #5 remains open and Draft; the integration branch has not been modified by this work.
- The branch selectively ports compatible analytic lensing/disk improvements from divergent PR #2. Do not merge PR #2 wholesale.
- Last code-bearing feature HEAD verified for the live two-pass test: `1c06aff8c84547148005675e121607e858c4a5bb`; integration base HEAD at that review: `8d1e70afa945bb88433710129db0fe86a874303d`.
- At that code-bearing checkpoint, the branch compared 176 commits ahead of integration and 0 behind. This documentation refresh adds documentation-only commits; recheck the live compare before merge.
- Last completed CI on the code-bearing checkpoint: [46664270273](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46664270273), successful. Each documentation-only push can trigger a separate workflow; check the current branch Actions page for the latest run rather than treating this older success as validation of later HEADs.
- The user has now run the current analytic Scene → HDR → Post smoke on the RX 5600 XT. The pasted test log does not include `git rev-parse HEAD`; do not infer the exact local SHA or dirty state from it. The current local branch name was observed as `work/native-lut-binary-loader`. Preserve the worktree and verify the PR head before further local changes.

### Target machine and confirmed GPU milestones

- Linux Mint 22.3 Cinnamon/X11, output HDMI-A-0 at 1920×1080.
- AMD Radeon RX 5600 XT (RADV NAVI10); device API 1.4.318.
- `VK_LAYER_KHRONOS_validation` is available. Synchronization Validation was enabled with `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`.

**1) LUT upload and descriptor setup passed.** The 10-second frame-loop test reported both synthetic 16-texel 1D images uploaded, two descriptor sets created, both frame-slot UBOs updated, 604 presented frames, and zero validation errors/warnings.

**2) Descriptor-backed shader sampling passed.** The user ran `tools/test_vulkan_scene_probe.sh --seconds 10 --output HDMI-A-0`. It created the pipeline, bound each matching frame-slot descriptor set, called both texelFetch-based LUT helpers and presented 608 frames. Synchronization Validation reported zero errors and zero warnings. The first run saw two same-extent 1920×1080 ConfigureNotify events and unnecessarily recreated the swapchain twice; commit `5fb60bc` filters those no-op events, and CI #91 passed with that correction.

### Interpreting the first analytic Scene → HDR → Post target image

Do not confuse the older LUT false-color sampling probe with the latest two-pass smoke. The latest smoke does execute `scene/shaders/singularity/scene_analytic.frag` as its Scene fragment shader, followed by `post_probe.frag`. The log's “Diagnostic two-pass pipeline only” means this is still a standalone smoke harness, not the integrated production wallpaper application.

The visible result is nevertheless expected to look much simpler than the original GARGANTUA-Δ9 scene because the test supplies deliberately synthetic data:

- The C++ harness creates a 16-entry deflection LUT with samples `index * 0.001`, so its entire range is only 0 to 0.015 radians (about 0.86°). This is not the generated physical deflection profile.
- All 16 disk-material entries are identical: `{K, S0.r, S0.g, S0.b} = {0.25, 0.12, 0.20, 0.35}`. This removes radial material/color variation and most of the intended disk structure.
- The shader samples the background as `gargSceneBackground(rayDirection, phase)`, not from the deflected outgoing/background direction. The calculated `outgoingDirection` currently affects the second disk-integration leg, but the stars and nebula are not gravitationally remapped. This is a direct reason the background does not visibly lens.
- The photon-ring term is a simple analytic Gaussian around a fixed impact-parameter radius; it is not a full higher-order photon-ring solution.
- Procedural disk grooves, turbulent filaments, arcs, meteors, holographic sweep and the other original overlays are not part of this smooth core.

### HDR Scene Render + Post — first target-GPU smoke passed; visual acceptance pending

- `VulkanSceneRenderTargets` owns two independent device-local `VK_FORMAT_R16G16B16A16_SFLOAT` images, views and framebuffers, one per frame slot. Scene extent is 55% of output, rounded to the nearest pixel and then up to an even value when odd (1920×1080 → 1056×594).
- Scene render pass starts `UNDEFINED`, clears/stores HDR and ends in `SHADER_READ_ONLY_OPTIMAL`. The external dependencies are whole-image scoped (no `BY_REGION`): previous Post fragment reads are ordered before a later slot write, and the Scene color write is visible to the following Post fragment read.
- `VulkanPostDescriptors` owns one linear/clamp sampler and two descriptor sets; each set references the HDR image view for the same frame slot. Resize waits for GPU idle and refreshes both views.
- `VulkanPresenter` records Scene → HDR → Post → swapchain in one command buffer and submit. The Scene and Post pipelines bind descriptor sets selected with the same `current_frame_`.
- `tools/tests/shaders/post_probe.frag` performs diagnostic Reinhard tone mapping and linear-to-sRGB conversion. It is not the final grade.
- **New analytic core:** `scene/shaders/singularity/analytic_disk_quadrature.glsl` implements the CPU reference's ordered Gaussian-coordinate nodes. It splits annulus intersections at the radial profile boundaries and horizontal closest point; subdivides radial changes; uses 3-point Gauss-Legendre on shallow path pieces, transformed Gaussian-coordinate quadrature on steep pieces, and exact erf integration for a vertical path. Nodes are visited in increasing path distance, including for negative vertical direction.
- `scene/shaders/singularity/scene_analytic.frag` uses that integration for both straight legs of the LUT-driven broken ray. It samples `K(r), S₀(r)` from the material LUT, applies the legacy `diskTint/beamF` correction to the source function only, and keeps one `T` across all intervals and both legs. The bend remains a Euclidean closest-point approximation, not an exact Schwarzschild geodesic.
- The two-pass smoke script compiles and executes this analytic Scene shader rather than the earlier LUT false-color fixture. It still uses the synthetic 16-texel arrays described above; the output is an early smooth-core diagnostic image, not final scene acceptance.
- Procedural grooves, arcs, meteors, holographic sweep, foreground volume and other visual overlays are deliberately not part of this core yet.

**CI status:** run [#139](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46652230173) caught the GLSL reserved identifier `half`; it was renamed to `halfSpan`. Run [#140](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46652887049) was cancelled by subsequent pushes. Run [#141](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46653455623) passed all 17 main steps; a subsequent full rerun [#148](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46655045123) also passed. Both compiled/validated `scene_analytic.frag`, `post_probe.frag`, and the two-pass harness.

**Target-GPU smoke result (user run, 2026-12-01):** the two-pass harness reported two RGBA16F targets at 1056×594, matching same-slot Post descriptors, `B8G8R8A8_UNORM` swapchain, FIFO presentation, 604 presented frames in 10 seconds, zero swapchain recreations, zero X11 resize events, zero Vulkan validation errors and zero warnings. This confirms target-device creation/use of the Scene→HDR→Post path and execution of the analytic Scene shader with the harness's synthetic LUTs. It does **not** establish final lensing, image quality, equivalence to the CPU quadrature corpus, production binary LUT loading, or application integration.

**Performance boundary:** the latest concurrent activity sample reports GFX 6% average / 12% P95 / 13% maximum and Memory 1.8% average / 3% P95 / 4% maximum over 72 samples at 500 ms. Because the 36-second sample spans the 30-second live test plus startup and idle tail, treat these only as coarse device-global activity. They do not measure shader duration, isolate this process, or explain a different task-manager engine graph. The two HDR images occupy about 9.57 MiB total at 1056×594/RGBA16F. Add per-pass Vulkan timestamp queries before judging Scene or Post cost.

### Other implemented native owners

- `lut_binary.h/.cpp`: strict little-endian v1 decoders and filesystem readers for `GARG1DLT` (72-byte header + float32 samples) and `GARG1DMT` (88-byte header + RGBA32F samples).
- `vulkan_lut_textures.h/.cpp`: 1D device-local LUT images, staging uploads, image views and shared sampler.
- `scene_render_ubo.h/.glsl`: five 16-byte `vec4` fields, fixed 80-byte std140 ABI with C++ offset assertions.
- `vulkan_scene_descriptors.h/.cpp`: set 0 binding 0 per-frame UBO, binding 1 deflection `sampler1D`, binding 2 disk-material `sampler1D`; two sets and two persistently mapped UBOs.
- `vulkan_scene_probe_pipeline.h/.cpp`: reusable fullscreen graphics-pipeline owner for Scene and Post probe stages.
- `vulkan_post_descriptors.h/.cpp`: per-frame Post sets and a linear/clamp sampler referencing the same-slot HDR views.
- `scene/shaders/singularity/analytic_disk_quadrature.glsl` + `scene_analytic.frag`: initial smooth analytic disk core; see the checkpoint above for its math and limitations.

### CI evidence

- Run [#78](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46639496030): descriptor owner + frame-loop compile passed.
- Run [#86](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46642387290): diagnostic sampling pipeline/harness + probe GLSL/SPIR-V passed.
- Run [#91](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46643781750): no-op ConfigureNotify filter and full test suite passed.
- Run [#92](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46644178626): documentation checkpoint passed.
- Run [#118](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46647391479): passed all checks with the HDR Scene Render target owner and 55% even-extent tests.
- Run [#139](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46652230173): exposed the GLSL reserved identifier `half`; fixed to `halfSpan`.
- Run [#140](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46652887049): cancelled by follow-up pushes.
- Run [#141](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46653455623): passed all 17 main steps, including compilation/SPIR-V validation of the analytic Scene shader, Post shader, and two-pass harness.
- CI still does not build the complete upstream `linux-wallpaperengine` application target.

### Next actions

1. Add Vulkan timestamp queries to the diagnostic two-pass harness, measuring Scene Render and Post independently. Keep query slots per frame in flight; read results only after the corresponding frame fence signals; avoid per-frame device-idle waits.
2. Convert timestamp ticks to milliseconds using `timestampPeriod`, respect `timestampValidBits` and counter wrap, discard warm-up frames, and print aggregate median/P95/max (plus sample count) rather than per-frame logs.
3. Run one instrumented target-GPU sample at the current 55% Scene scale. Then compare selected 70% and 100% Scene scales to separate Scene pixel cost from the full-resolution Post pass.
4. Replace synthetic 16-entry LUT arrays with generated/decoded `GARG1DLT` and `GARG1DMT` assets in the probe. Validate file metadata against the Scene UBO. Do not commit generated binaries until the asset path and parameters are stable.
5. Correct the background mapping so stars/nebula use the properly derived deflected/asymptotic direction; first verify bend sign/orientation with a high-contrast coordinate background.
6. Compare GLSL quadrature against the CPU reference corpus, including negative vertical direction, shallow/steep paths, both annulus intervals and both broken-ray legs. Record observed node counts and optimize only against the numerical error budget.
7. Capture deterministic output and compare against the legacy visual reference; add disk grooves/turbulence, arcs, meteors and holographic layers separately. Keep volumetric raymarching disabled.
8. Integrate the verified Scene/Post owners into the existing application lifecycle. Only then proceed with staged Sokol/Slang removal; do not re-import upstream.



### Do not repeat

- Legacy resize/recreation before present fences already passed: 1920×1080 → 1680×1050 → 1920×1080, 3587 presents, 2 recreations, 2 X11 resize events, 2 RandR events; a separate SyncVal resize run reported 3583 frames, 2 recreations and 0 validation errors/warnings.
- Present-fence static-extent runs already passed: 1805 frames/30 seconds and 3604 frames/60 seconds twice, all 0 recreations and 0 validation errors/warnings.
- The only older WSI lifecycle gap is a real resize/recreation with `VK_EXT_swapchain_maintenance1` present fences enabled. It is separate from the newly accepted LUT upload check; perform at most one dedicated run if needed.
- Do not repeat static presenter, LUT-upload, LUT-sampling or the same synthetic two-pass smoke as generic progress. The next GPU run should answer a new question: real LUT loading, visual lens mapping, or measured per-pass timing.

## Project goal

- Repository: https://github.com/Modiknemalama/purple-hole-wallpapers
- Product: a specialized, self-contained application for the single GARGANTUA-Δ9 scene.
- It is a fork based on AzPepoze/linux-wallpaperengine, not a separate launcher and not an unrelated greenfield rewrite.
- Final graphics/window path: direct Vulkan 1.2 + Xlib/XRandR; XInput2 only for the global click pulse if retained.
- Sokol App/GFX is excluded from the final runtime.
- Keep xmake initially; compile fixed GLSL stages to SPIR-V at build time.
- No audio now or in the future.

## Git state — do not confuse local and remote

Pinned upstream:
- Repository: https://github.com/AzPepoze/linux-wallpaperengine
- Commit: `dbc43d6447609a8845817fe0d5fb5bc473bee625`

User-confirmed local integration:
- Local target clone: `~/src/purple-hole-wallpapers`
- Local branch: `integration/upstream-azpepoze-dbc43d6`
- Import merge commit: `b2cc18fec415a054c7aced032fa503cf2ba583a8`
- First parent: target history `f1e5faa80600da4e162cfe0508ecb5c210dad42c`
- Second parent: pinned upstream `dbc43d6447609a8845817fe0d5fb5bc473bee625`
- User verified `git merge-base HEAD dbc43d6447609a8845817fe0d5fb5bc473bee625` returns the pinned upstream SHA.
- Import commit staged 497 added files, 0 modified and 0 deleted target files. Required project docs, scene files, upstream `src/app/main.cpp`, `xmake.lua`, `LICENSE` and `.gitmodules` were present. No unresolved conflicts or staged deletions.
- README conflict was resolved in favor of the target README.
- The integration branch is published on GitHub. Its imported upstream merge commit is reachable from `integration/upstream-azpepoze-dbc43d6`; public `main` remains a separate branch.
- Public remote `main` was checked on 2026-11-29 at `1051921bcd5eba3c98f37eebea020ad4b6ee693d`. It contains docs and scene assets, but no imported upstream `src/`, `xmake.lua` or full `third_party/` tree. Re-check the live branch before work.
- Python cache directories are ignored by `.gitignore`; verify the live local status before making source changes.
- Keep changes on the integration branch and use normal fast-forward pulls/pushes; never force-push or overwrite a branch that has moved.

## Source and provenance

- Correct upstream is AzPepoze/linux-wallpaperengine, C++20/Sokol/xmake. Do not confuse it with Almamu/linux-wallpaperengine (different CMake/OpenGL project).
- Gargantua-Delta9 PR #1: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1, head `34bac7b1662ef22ba31f9f7e76cb706983fb34d7`. It is a scene patch reference, not the complete engine.
- Preserve GPL-3.0 and third-party notices. Do not copy PR audio remnants, `scene.pkg` or `sounds/gargantua-ambient.wav`.
- The imported upstream Wayland gitlink is `third_party/wlr-protocols`; it was not initialized. Initial product target is X11-only.

## Confirmed architecture decisions

- Direct Vulkan 1.2 + Xlib surface; XRandR for output geometry/selection.
- No Sokol App/GFX, Slang runtime, QuickJS, miniaudio/audio, FFmpeg/VA-API/video, Qt WebEngine, MPRIS, generic scene/layer/effect runtime, PKG/VFS, Wayland in the initial target, SDL/GLFW, VMA/vk-bootstrap/Volk/Vulkan-Hpp unless evidence changes a decision.
- Keep xmake initially; explicitly enumerate target sources instead of globbing the whole upstream tree.
- Build GLSL 450 to SPIR-V with glslangValidator; use spirv-val in build/test workflows.
- Fixed scene pipeline remains two passes: Scene Render into linear HDR RGBA16F intermediate, then post-process to SDR swapchain. The existing raymarch shader is a legacy visual reference; the approved target Scene Render uses 1D lensing LUT + analytic disk integration without runtime raymarching.
- Keep two frames in flight and per-frame intermediate resources to avoid read/write overlap.
- Preserve scene math, timing, camera, pointer parallax and 1.6-second click pulse during API port.
- Pause only when the active window has BOTH `_NET_WM_STATE_MAXIMIZED_HORZ` and `_NET_WM_STATE_MAXIMIZED_VERT`. Do not substitute fullscreen and do not scan all stacked windows.

## Scene/shader findings

Files:
- `scene/shaders/singularity/raymarch.frag`
- `scene/shaders/singularity/post.frag`
- `scene/effects/singularity/effect.json`
- `scene/materials/singularity/raymarch.json`
- `scene/materials/singularity/post.json`
- `scene/scene.json`

Raymarch:
- Main loop cap 160, current `uSteps=80`.
- `diskSample` meteor loop cap/current value 48.
- Procedural `pnoise`/four-octave `pfbm` are used in disk/volume/background.
- Current `uNebula=0`, but `nebula(vd)` is still called unconditionally and computes noise before multiplying by zero. Guarding this call is the first source-level optimization candidate; verify pixel equivalence.
- Current settings also disable jets, holographic rings, foreground volume and atmosphere via zero uniforms; check branch guards before assuming disabled work is free.

Post:
- 3 base RGB texture samples for chromatic aberration.
- 10 radial-ray samples, currently disabled (`uRays=0`).
- 8 glow samples, enabled (`uGlow=1`).
- 16 anamorphic streak samples, enabled (`uAnam=0.16`).
- Current nominal count: 27 texture sampling operations per fragment, not 27 guaranteed physical VRAM transactions.
- Also performs glitch/ripple coordinate warps, radial shadow, scanlines, tear, vignette, tone/color transform, gamma and grain.

Performance decision:
- Do NOT merge the whole post shader into Scene Render by default. Spatial effects need neighboring/displaced samples of the completed image. Reproducing them in the first pass would require extra scene evaluations or would change/drop effects.
- Keep two passes for the native renderer. Profile Scene Render and post separately.
- Evaluate selective fusion only for pixel-local operations (shadow/vignette/scanline/tear/final color/grain) or coordinate warps after exact coordinate mapping is understood.
- Keep chromatic aberration, glow and anamorphic streaks in post initially.
- Legacy-reference-only optimization candidate: skip `nebula(vd)` when `uNebula == 0`; this is not part of the target analytic Scene Render.
- Do not reduce glow/anamorphic taps until GPU timing and image A/B comparison exist.
- Detailed analysis: `docs/SHADER_PIPELINE_OPTIMIZATION.md`.

## Resolution correction — important

- Scene script uses `OUTPUT_SCALE = 0.55` and sets `uRes = (W*0.55, H*0.55)`. This uniform does not allocate/resize Vulkan images.
- Upstream effect-chain dimensions come from the engine effect resolution. The named target `_rt_SingularityBH` is configured with `scale: 1`; its pass render scale is derived from this target scale. The second pass without a named target renders at the effect-chain dimensions too.
- Thus both passes use the effect-chain resolution. If launch effect resolution is 1056×594, both passes render at 1056×594; final layer composition scales to the physical desktop output.
- Do not state that Scene Render is 1056×594 while post is 1920×1080; both passes use the effect-chain extent.
- The exact launch effect resolution and native baseline screenshot/FPS are still unverified. Keep physical output extent, effect extent and shader `uRes` as separate values in the native design.

## Workstation and unverified runtime facts

- Linux Mint Cinnamon X11.
- AMD Radeon RX 5600 XT / RADV NAVI10.
- Previously used output: HDMI-A-0, 1920×1080.
- Earlier xwininfo confirmed an old renderer window at 1920×1080. A native PNG capture was not confirmed.
- The Vulkan/Xlib smoke harness builds and runs on the target GPU, and VK_LAYER_KHRONOS_validation plus Synchronization Validation have been exercised as recorded above.
- The complete application build, production Scene Render/Post integration, native scene screenshot/A/B comparison and final-scene performance baseline remain unverified. Diagnostic Scene/Post GPU timestamp timings have since been collected; see the current checkpoint at the top of this file.
- Do not treat the smoke harness’s approximately 60 accepted presents per second as a final-scene performance benchmark.

## Analytic lensing / disk prototype — merged into integration branch; production runtime pending

User clarification (2026-11-29): the old disk volume was deliberately disabled at `uThick=0.01` to avoid artifacts. Do not re-enable the old volume branch and do not restore runtime raymarching for disk thickness. The approved target is analytic disk thickness integrated along a 1D-LUT-bent path.

### Integration status

- The prototype source originated on `work/analytic-lensing-disk-prototype`, created from public main `1051921bcd5eba3c98f37eebea020ad4b6ee693d`. That separate prototype branch is still not the product branch and is not merged into public `main`.
- Its changes **are already merged into** `integration/upstream-azpepoze-dbc43d6` by merge commit `58efff82d7360cab01fd3e86f5e2c1b7019f6707` (first parent: upstream source-import merge `b2cc18fec415a054c7aced032fa503cf2ba583a8`). Do not fetch/re-merge the prototype branch as a pending task.
- Integrated files include `docs/ANALYTIC_LENSING_DISK.md`, `tools/generate_deflection_lut.py`, numerical tests, and `scene/shaders/singularity/analytic_disk.glsl`.
- `tools/tests/shaders/analytic_disk_compile.frag` is a compile-only GLSL 450 fixture that includes the helper. CI installs glslang/spirv-tools and runs `xmake validate-shaders`; this checks the helper call graph in the fixture, not a production Scene Render shader.
- The original prototype implementation commit was `ff45e989aae3926b2c60c43317cefa038565dd01`; it is included in the merge history.

### Verified prototype properties and limitations

- The initial Python reference suite had 11 tests (5 LUT tests + 6 analytic disk math tests); CI now runs the repository Python test discovery.
- The default LUT is 2048 float32 samples. Its 72-byte header plus 8192-byte payload produces an 8264-byte file.
- The documented numerical spot checks found less than 1e-7 rad difference between the tested 512- and 2048-step quadrature runs, and less than 0.001 rad maximum interpolation error in the 1000-point sweep.
- The 1D LUT stores total deflection angle versus impact parameter for an observer radius near 24M. It does not store the full geodesic `r(phi)`; the initial path is a two-segment thin-lens/broken-ray approximation. If far-side lensing is inadequate, evaluate a 2D trajectory LUT, not runtime raymarching.

### Remaining renderer integration

At that earlier integration checkpoint, the analytic path was not wired into the production application. The later PR #5 feature branch now contains an opt-in diagnostic Scene→HDR→Post path, generated-binary LUT loading in the timestamp harness, and independent Scene/Post GPU timings. The main application lifecycle remains on Sokol/Slang; production asset startup, background remapping, screenshot A/B and visual acceptance are still open.

Next tasks:

1. Re-check the user's local `~/src/purple-hole-wallpapers` status and HEAD; preserve uncommitted changes and diagnostics in `~/src/linux-wallpaperengine`.
2. Continue from the already-merged helper and compile fixture. Do not re-import or re-merge `work/analytic-lensing-disk-prototype`.
3. Design the production Vulkan GLSL 450 Scene Render fragment shader and its UBO/descriptor contract; keep the compile fixture as a small isolated regression test.
4. Implement binary LUT loading for the `GARG1DLT` format, validate header/range/camera-radius assumptions, and check sampled-image format support.
5. Connect impact-parameter calculation, the broken-ray path, analytic annulus intervals, Gaussian column integration and optical-depth compositing in the production shader.
6. Build per-frame RGBA16F Scene Render targets and keep the Post-processing pass separate.
7. Preserve the old raymarch render as a reference; run fixed-time/camera A/B screenshots and per-pass GPU timestamp measurements on the RX 5600 XT.
8. Only after visual/performance acceptance, switch the target Scene Render path; do not re-enable volumetric raymarching for disk thickness.

## Workflow rules

- Read `AGENTS.md`, this file, `DEVELOPMENT_PLAN.md`, `DEPENDENCY_AUDIT.md` and the relevant skill before editing.
- Always re-check the live branch and fresh file SHA before GitHub edits.
- Keep source import, baseline build, Vulkan renderer, shader optimization and dependency removal as separate commits.
- Do not run destructive Git commands in `~/src/linux-wallpaperengine`; it contains user diagnostic changes.
- Never claim unperformed builds, captures, benchmarks or tests.


## Historical development checkpoint — 2026-12-01 — CPU LUT, Vulkan upload and descriptors

The review branch is `work/native-lut-binary-loader`, based directly on integration. PR #5 remains a draft. Do not describe it as merged.

### Analytic prototype changes ported selectively

PR #2's history diverges substantially from integration (99 commits ahead / 794 behind at the comparison checkpoint), so compatible changes were ported by file rather than merging that branch. The port contains:
- Scene-compatible deflection LUT defaults: `uLens=0.9`, `M_eff=0.45`, observer radius 24, critical impact (3\sqrt{3}M), finite-observer local tangent domain and matching flat reference angle.
- Radial disk material LUT generator, strict Python v1 readers, bounded Gaussian-coordinate quadrature references, directional source correction and ordered front-to-back transfer tests.
- GLSL helper coverage for LUT sampling, broken-ray approximation, annulus intervals, directional source and transmittance accumulation.
- These CPU/GPU helper results are limited by the test corpus and remain a stylized broken-ray approximation, not exact Schwarzschild geodesics or a global quadrature error bound.

### Native C++ CPU decoders

- `src/app/graphics/vulkan/lut_binary.h/.cpp`: strict little-endian v1 decoders and filesystem loaders for `GARG1DLT` (72-byte header + float32 payload) and `GARG1DMT` (88-byte header + RGBA32F payload).
- `tests/lut_binary_reader.cpp`: malformed and valid-file coverage; `tools/test_lut_binary_reader.sh` compiles with warnings-as-errors.
- The decoders validate the entire header and payload before publishing output; no Vulkan resource is allocated in the decoder.

### Native Vulkan 1D LUT images — target-device accepted

- `VulkanLutTextures` queries sampled/transfer-destination format support and 1D limits for `R32_SFLOAT` and `R32G32B32A32_SFLOAT`.
- It allocates device-local images, stages float32 payloads, flushes non-coherent staging memory, records `UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL`, waits an upload fence, then owns both image views and one nearest/clamp sampler.
- User ran this path on RX 5600 XT / RADV NAVI10 with Synchronization Validation. Both synthetic 16-texel textures uploaded; the 10-second clear-only frame loop presented 604 frames; 0 swapchain recreations; 0 validation errors; 0 warnings; the purple frame remained visible.
- This is target-GPU upload evidence. It does not yet verify shader sampling, file-based production assets or scene output.

### Scene Render descriptor ABI — added after the GPU upload test

Files:
- `scene_render_ubo.h` and `scene_render_ubo.glsl`: five 16-byte vec4 fields, 80-byte std140 ABI, C++ static assertions for alignment/size/offsets.
- `vulkan_scene_descriptors.h/.cpp`: set 0 binding 0 per-frame UBO; binding 1 deflection sampler1D; binding 2 disk material sampler1D.
- Two independent UBO buffers and descriptor sets map to two frames in flight. Update only after the matching frame-slot fence signals; non-coherent mapped UBO memory is flushed.
- `scene_render_descriptor_probe.vert/.frag` compile fixture keeps UBO/sampler binding and the analytic helper include call graph under SPIR-V validation.
- The frame-loop smoke now uploads both LUTs, creates descriptor sets and updates finite UBO test values for both slots before presenting.

Historical status at the time this descriptor checkpoint was written: it had not yet been confirmed on the target GPU. This was subsequently superseded by the diagnostic Scene→HDR→Post runs and timestamp benchmarks under Synchronization Validation. The lifetime rule remains: destroy descriptor sets/UBOs before LUT image views/sampler, and destroy pipeline layouts before descriptor-set layouts.

### CI evidence and new checks

- Actions run #45 passed parser tests, uploader compile, linked frame-loop harness, Python, shader/SPIR-V, Xlib and Vulkan smoke compile checks.
- Actions run #50 passed documentation follow-up.
- Actions run #54 passed migration/branch documentation.
- New descriptor code and the matching GLSL probe add compile/link and SPIR-V checks in the current workflow. Check the latest PR head's run before marking these new checks as passed.
- CI still does not build the complete `linux-wallpaperengine` application target.

### Next engineering steps

1. The target-device Scene → HDR → Post smoke is now complete. Do not repeat the same synthetic-data probe merely to collect another FIFO frame count.
2. Implement non-blocking Vulkan timestamp queries for Scene Render and Post; add a concise aggregate report and preserve fence-safe query reuse.
3. Replace the synthetic 16-texel tables with strict binary-file reads and the real generated LUT payloads; validate physical metadata and UBO agreement.
4. Fix background lens remapping and verify orientation with a diagnostic coordinate/star field.
5. Validate GLSL quadrature against the CPU corpus and measure observed node counts before restoring procedural detail.
6. Continue toward the native application lifecycle only after these diagnostic stages. Keep direct Vulkan 1.2 + Xlib/XRandR, the separate HDR/Post invariant, and the no-raymarch/no-audio constraints.


## Historical checkpoint — 2026-12-01 — One-command Vulkan benchmark (before first target-device run)

The feature branch now contains a draft benchmark harness. Read docs/VULKAN_BENCHMARKS.md before running it.

- Runner: tools/run_vulkan_benchmarks.sh
- Defaults: tools/vulkan_benchmark_profile.env
- Report generator: tools/summarize_vulkan_benchmarks.py
- Scene scale matrix: 55/65/70/75/80/100%.
- Post comparison: minimal and synthetic spatial27 (27 texture-sampling operations).
- Four GPU timestamp queries per frame slot measure Scene and Post separately; query reuse is fence-safe.
- Real GARG1DLT/GARG1DMT file loading is supported by the Scene probe; no-argument smoke still uses synthetic 16-entry tables.
- Default run is 12 × 10-second live variants, preceded by Python/C++/GLSL compile tests and binary LUT generation. A confirmation prompt appears before temporary desktop windows are mapped.
- Reports are written to a timestamped /tmp/gargantua-vulkan-bench-* directory.

The harness is diagnostic-only: Scene uses the current analytic probe shader, spatial27 is synthetic, and this is not final-app performance or visual acceptance. At the time this historical checkpoint was written, no target-device benchmark results had yet been collected; the later full sweep and focused three-repeat retest are recorded in the current checkpoint at the top of this file.


## Visual A/B checkpoint — 2026-12-01 — captured-ray foreground disk

The user's first RX 5600 XT analytic Scene→HDR→Post capture was compared with the supplied legacy reference. In addition to the smooth disk/ring differences, the analytic shadow boundary visibly cut through the bright disk crossing the black-hole silhouette.

Source-level diagnosis (not a visual guess): legacy `raymarch.frag` retains `col` accumulated before its `r < 1.0` capture event and suppresses only background + artistic ring terms for captured rays. The analytic Scene shader had an early `impact <= bCritical` return before `gargBuildBrokenRay` and disk integration, so captured rays lost all foreground disk radiance. Legacy `post.frag` also has a luminance-aware radial shadow mask; diagnostic `post_probe.frag` is currently only a tone mapper.

The correction now being validated on this branch removes the premature impact return. Status-2 captured rays integrate only the incoming straight leg up to the Euclidean closest point using the existing disk LUT, bounded quadrature and shared transmittance, then return without background/outgoing ray/photon-ring contribution. This preserves the black capture region where no disk is in front while allowing near-side disk light to cross it. This remains an approximation, not a reconstruction of captured Schwarzschild geodesics or repeated disk crossings.

New Python regression coverage checks the captured branch's integration/order contract and the incoming-leg bound. Run the latest Actions check and then repeat the real-LUT Scene probe on RX 5600 XT with the same camera/phase as the legacy capture. Do not mark the visual issue accepted until the new screenshot is reviewed.


### Follow-up code comparison — legacy ring coordinate

A further mismatch was found in the analytic ring term. Legacy `raymarch.frag` defines two Gaussian accents around the ray's physical closest radius (`minR=1.45` and `1.28`), whereas the analytic shader incorrectly centered a narrow Gaussian at `1.28*bCritical`. These are different coordinates: for `M=0.45`, `r=1.45` maps to impact parameter about `2.35435` (about `1.00688*bCritical`), not `1.28*bCritical`. The old profile is still strong at the critical edge; the old analytic profile was nearly zero there.

The shader now recovers the Schwarzschild outer turning radius from impact parameter with the closed-form cubic inversion and reapplies both legacy Gaussian profiles and amplitudes. New CPU reference tests cover the critical radius and a known `r=1.45` round trip. This is code/model validation; the updated ring still requires target-GPU visual review.


## Current verified checkpoint — 2026-12-01 — captured-ray disk and ring profile

Latest code-bearing commit: `37b56cb0a5f62eed725e7365a5a2a2c0619a2d5b` (`fix: map analytic ring profile to turning radius`). GitHub Actions run [#46720572781](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46720572781) completed with **success** on this exact SHA. Passed steps include static analysis, Python reference tests, C++ LUT reader tests, Vulkan LUT uploader compile, analytic GLSL and production `scene_analytic.frag` compile + SPIR-V validation, descriptor/helper fixtures, native Xlib/Vulkan smoke builds, HDR extent test, and Scene→HDR→Post probe build. The cancelled earlier attempt #46719617858 is not the accepted result.

### Visual A/B source findings and correction

- The supplied new/legacy captures show a near-black cut through the central disk in the analytic image. The legacy Scene retains radiance accumulated before its `r < 1.0` capture event; the analytic shader previously returned before disk integration for `impact <= bCritical`. Captured status now integrates the incoming straight leg up to the Euclidean closest point with the existing disk LUT/quadrature/Beer–Lambert transfer, then returns without background, outgoing leg or photon-ring accent.
- The analytic ring profile previously mixed impact parameter with the legacy physical closest-radius coordinate. It now maps impact parameter to the Schwarzschild outer turning radius and applies both legacy radial Gaussian profiles at 1.45 and 1.28.
- These are bounded analytic corrections, not exact reconstruction of captured trajectories or the legacy numerical orbit. The diagnostic Post is still tone-map-only; the legacy luminance-aware radial shadow mask and remaining enabled Post effects are not yet ported.

### Next acceptance gate

Pull the latest branch locally and rerun `tools/test_vulkan_scene_probe.sh` on the RX 5600 XT with the same real `GARG1DLT/GARG1DMT` files, camera, phase and 100% Scene scale. Capture the probe window only. Review whether the foreground disk now crosses the silhouette without background leaking into captured rays, and whether both ring lobes match the legacy reference. CI success is compile/test evidence only; visual acceptance remains pending. PR #5 remains Draft and unmerged.


## Latest user crop — lower front/back merge

The user uploaded a cropped black-hole image to the separate repository `Modiknemalama/Gargantua-Delta9`: [`test-screen/уже обрезан.jpeg`](https://github.com/Modiknemalama/Gargantua-Delta9/blob/main/test-screen/%D1%83%D0%B6%D0%B5%20%D0%BE%D0%B1%D1%80%D0%B5%D0%B7%D0%B0%D0%BD.jpeg), commit `72f576e5a2373d929b09929c0c78e666d22da48c`. The image commit does not identify the renderer code SHA that produced it.

Observed: the upper/back arc is comparatively distinct, while the lower bright structures merge into a broad cyan-violet bridge. Code comparison found a major shape mismatch: legacy `diskSample()` evaluates the thin `y=0` plane crossing; its volume branch is disabled by `uThick=0.01` with a strict `>0.01` guard. The analytic path instead uses a Gaussian volume `H=0.10+0.035r`, equivalent to FWHM about 0.284–0.673 scene units over the disk. Its LUT preserves normal-incidence integrated alpha, not the thin sheet's edge-on projected shape. The two-segment broken-ray path is also an approximation near the photon sphere; the radial glow is a third possible contributor.

Next: controlled GPU A/B, changing one factor at a time (thin H with matching LUT metadata + shader H; then ring-glow off/on; then path-intersection diagnostics if needed). Do not combine changes or restore the legacy raymarch. See the latest section in `docs/LEGACY_SCENE_VISUAL_AUDIT.md`.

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
