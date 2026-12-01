# Native Vulkan benchmark harness

Status: the benchmark infrastructure is implemented and the first full 12-variant target-device sweep completed on the RX 5600 XT on 2026-12-01. The results are diagnostic GPU timings, not visual or full-application acceptance. Repetition and a validation-layer activation check remain outstanding.

## First full target-device run — 2026-12-01

The user ran the default profile with `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` and `--skip-tests`. All 12 variants completed successfully on AMD Radeon RX 5600 XT (RADV NAVI10), output HDMI-A-0 at 1920×1080.

- Scene target scales: 55%, 65%, 70%, 75%, 80%, 100%; Post: `minimal` and synthetic `spatial27`; one repetition; 10 seconds per variant.
- Both per-frame HDR targets were created for every run. GPU timestamps were enabled with 64 valid bits and a 10 ns timestamp period.
- Each variant presented 604–605 frames and produced 604–605 timestamp records before warm-up removal. The summary retained 484–485 samples per variant after discarding the first 120 frames.
- All 12 harness runs passed. Each reported 0 Vulkan validation errors and 0 warnings.
- The pasted console output does not explicitly identify whether `VK_LAYER_KHRONOS_validation` was enabled for this particular benchmark process. The environment variable was set, but the result's `system_info.txt` / run logs should be checked for explicit layer activation before describing this as a confirmed Synchronization Validation pass.

| Scene scale | Post | Samples | Scene median ms | Post median ms | Combined P95 ms |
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

### Interpretation and caveats

- Scene median rose from 0.9903 ms at 55% to 2.2292 ms at 100%. The 80% result was 1.5645–1.5668 ms across the two Post profiles; 100% was about 2.22 ms. These are measurements of the current analytic diagnostic shader and its HDR target, not the finished scene.
- The `spatial27` synthetic Post workload measured 0.8108–1.1521 ms median. It is a fixed-cost 27-fetch approximation, not the production Post shader.
- `minimal` Post was about 0.124–0.144 ms in five of six scale pairs, but the 70% run reported 0.6872 ms. Treat that point, and the elevated combined P95 values in several runs, as an unresolved outlier until repeated.
- The first run used one repetition per combination. Do not select a final default resolution from this single sweep. An 80% Scene scale is a useful candidate for a follow-up visual/performance comparison, not an accepted default.
- These intervals measure the Scene and Post GPU command ranges. They do not measure CPU work, compositor/display latency, final image quality, the complete wallpaper application, or final production shader cost. FIFO frame counts are not an uncapped FPS benchmark.


## One-command workflow

From the repository root on Linux Mint/X11:

~~~bash
git pull --ff-only
bash tools/run_vulkan_benchmarks.sh --test-only
~~~

The first command synchronizes the feature branch. The second runs the Python reference tests, C++ LUT reader, native Vulkan/Xlib compile checks, extent tests, Scene/Post GLSL/SPIR-V checks and optional xmake checks, then exits without opening a desktop window.

To run the complete suite and benchmark sweep:

~~~bash
bash tools/run_vulkan_benchmarks.sh
~~~

For target-device synchronization validation, start it with the loader's synchronization-validation enable:

~~~bash
VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT bash tools/run_vulkan_benchmarks.sh
~~~

This only provides validation evidence when VK_LAYER_KHRONOS_validation is installed and actually enabled. Check each run log for the validation-layer status and require zero reported validation errors/warnings; a zero count with the layer unavailable is not a validation pass.

The runner checks that the configured XRandR output is connected and asks for confirmation before starting the live GPU runs. Each run creates a temporary diagnostic window over that output. Do not pass --yes until the overlay warning has been reviewed.

## Default profile

Configuration lives in tools/vulkan_benchmark_profile.env:

| Setting | Default | Meaning |
|---|---:|---|
| BENCH_OUTPUT | HDMI-A-0 | XRandR output |
| BENCH_SECONDS | 10 | Live duration for each variant |
| BENCH_SCALES | 55 65 70 75 80 100 | Linear Scene resolution percentages |
| BENCH_POST_MODES | minimal spatial27 | Post workload profiles |
| BENCH_REPEATS | 1 | Repetitions per combination |
| BENCH_WARMUP_FRAMES | 120 | Initial timestamp frames excluded from statistics |
| BENCH_LUT_PROFILE | benchmark | LUT generation quality/time profile |
| BENCH_OBSERVER_RADIUS | 24.3090620963 | Observer radius matching the Scene camera vector norm |
| BENCH_RESULT_ROOT | /tmp | Parent folder for result sets |

The default sweep is 6 Scene scales × 2 Post profiles × 1 repetition = 12 live runs, roughly 120 seconds of GPU rendering, plus test/build/LUT-generation startup. At 1920×1080, the Scene extents are 1056×594, 1248×702, 1344×756, 1440×810, 1536×864 and 1920×1080. Post remains at the full swapchain extent for every run.

The second repetition reverses Scene-scale order to reduce simple order/temperature bias. For more stable comparative results, use at least 3 repetitions and keep the display mode, desktop session, power state, background activity and driver settings unchanged.

## CLI examples

Short smoke benchmark after the test suite has already passed:

~~~bash
bash tools/run_vulkan_benchmarks.sh --skip-tests --seconds 5 --scales "55 75 100" --post-modes "minimal spatial27"
~~~

Longer comparison:

~~~bash
bash tools/run_vulkan_benchmarks.sh --seconds 20 --repeats 3
~~~

Only Scene scale sweep:

~~~bash
bash tools/run_vulkan_benchmarks.sh --scales "55 65 70 75 80 100" --post-modes minimal
~~~

Use the full-resolution default LUT generators instead of the quicker benchmark LUT profile:

~~~bash
bash tools/run_vulkan_benchmarks.sh --lut-profile production
~~~

Reuse already-generated LUT files:

~~~bash
bash tools/run_vulkan_benchmarks.sh --deflection-lut /path/to/schwarzschild_deflection.g1d --material-lut /path/to/disk_material.g1d
~~~

Other controls: --output, --seconds, --scales, --repeats, --warmup-frames, --post-modes, --results-dir, --skip-tests, --test-only, --yes. Run with --help for the complete list.

## What is actually measured

The presenter owns four Vulkan timestamp queries per frame slot:
1. Scene pass start
2. Scene pass end
3. Post pass start
4. Post pass end

There are two frame slots. A slot's query results are read only after its frame fence signals; the query pool is reused only after that slot is safe. Results are collected without a per-frame device-idle wait. Tick deltas account for the selected graphics queue family's timestampValidBits, counter wrap and the device's timestampPeriod.

Each raw CSV contains frame,scene_ms,post_ms. The summarizer discards frame IDs up to the configured warm-up count and produces median, P95, max, mean and sample count for Scene, Post and the per-frame Scene+Post sum.

These timestamp intervals are the GPU command ranges for the two render passes. They do not measure CPU work, present-engine/display scanout latency, desktop composition, or the full application's frame pacing.

## Test profiles and interpretation limits

### Scene scale

The Scene Render target uses the selected percentage in both dimensions. The current attachment remains linear HDR VK_FORMAT_R16G16B16A16_SFLOAT; the Post pass remains full-resolution. This comparison isolates Scene pixel-count cost while holding Post resolution fixed.

### Post minimal

One HDR texture sample plus basic tone mapping/output conversion. It is a low-cost comparison profile, not a port of the final Post shader.

### Post spatial27

A synthetic, fixed-cost workload with 3 chromatic samples + 8 glow samples + 16 anamorphic samples. It approximates the enabled spatial sample count in the legacy Post shader. It is not a full port of the legacy shader and is not the final production Post implementation.

### Scene shader and LUTs

The Scene pass uses the current analytic diagnostic shader and strict file-based GARG1DLT/GARG1DMT decoders. The benchmark LUT is calibrated to the actual probe camera vector (19.8, 3.84, -13.57), whose length is approximately 24.3090621. This is deliberately not rounded to 24.0: the impact-parameter helper uses the length of that camera vector. The default benchmark LUT profile uses fewer samples/steps to reduce offline setup time; production uses generator defaults. The LUT metadata is checked against the benchmark's Scene UBO contract before upload.

The diagnostic probe freezes the fallback material camera position rather than executing the SceneScript camera/parallax animation. SceneScript varies cameraDistance around 24 scene units; the fixed LUT radius here is therefore a benchmark calibration for this frozen camera pose, not a claim that the final animated scene has a constant observer radius. When typed runtime SceneState is integrated, camera/LUT radius agreement must be revisited alongside the animation.

This harness provides useful comparative GPU timings for the current analytic diagnostic shader. It does not constitute visual acceptance, a benchmark of the complete wallpaper application, or final-scene performance. The current shader's background mapping and scene-detail layers still require integration and visual validation.

## Result layout

By default, each run creates a timestamped folder under /tmp/gargantua-vulkan-bench-YYYYMMDD-HHMMSS:

- benchmark_manifest.txt: branch/commit, parameters and LUT file paths.
- system_info.txt: OS, Vulkan summary, XRandR and PCI GPU information when tools are installed.
- lut/: generated binary tables.
- logs/: concise per-variant run logs.
- raw/: per-frame timestamp CSVs.
- benchmark_summary.csv, benchmark_summary.json, benchmark_summary.md: aggregated report.

Use a new result directory for each complete run. The default timestamped directory avoids mixing old raw CSV files with a new result set.

## Requirements

- Python 3, C++20 compiler, glslangValidator, spirv-val.
- X11/XRandR development/runtime packages and Vulkan loader/headers.
- xrandr with the selected connected output.
- xmake and cppcheck are optional for the final optional checks in the test stage.

The runner does not run the entire application target. It builds the diagnostic harness directly, as the full native renderer has not yet been integrated into the application lifecycle.

## Next benchmark improvements

1. Repeat the scale/Post comparison at least 3 times with stable display, power and desktop conditions. Investigate the 70% `minimal` Post result (0.6872 ms versus roughly 0.12–0.14 ms elsewhere) and the larger-than-expected combined P95 tails.
2. Inspect `system_info.txt` and run logs from the first result directory to record explicit validation-layer activation; the console excerpt reports zero diagnostics but does not print the layer-enabled line.
3. Add deterministic image captures and a visual sharpness/aliasing comparison for thin disk/arc/ring details before choosing a default Scene scale. Treat 80% as a candidate only.
4. Only after the production Post shader is ported, replace the synthetic `spatial27` workload with exact production Post benchmarks.
5. Keep RGA/RGP or RADV tracing as a separate shader/ISA investigation stage; do not make those tools a prerequisite for the timestamp suite.
