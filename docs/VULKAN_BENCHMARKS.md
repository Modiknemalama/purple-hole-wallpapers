# Native Vulkan benchmark harness

Status: benchmark infrastructure and command-buffer instrumentation are implemented on work/native-lut-binary-loader. The first full target-device suite has not yet been run. Compile/unit/CI status must be checked against the latest branch head before claiming it passed.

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

1. Run the default 12-variant suite on the RX 5600 XT with Synchronization Validation enabled; confirm zero validation warnings/errors for every run.
2. Repeat the sweep 3 times and compare variance before using the results to choose a default Scene scale.
3. Add deterministic image captures and a visual sharpness/aliasing comparison for thin disk/arc/ring details.
4. Only after the production Post shader is ported, replace the synthetic spatial27 workload with exact production Post benchmarks.
5. Keep RGA/RGP or RADV tracing as a separate shader/ISA investigation stage; do not make those tools a prerequisite for the timestamp suite.
