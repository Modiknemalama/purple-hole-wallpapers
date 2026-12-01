#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "$0")/.." && pwd)"
# shellcheck source=tools/vulkan_benchmark_profile.env
source "$repo_root/tools/vulkan_benchmark_profile.env"

output="$BENCH_OUTPUT"
seconds="$BENCH_SECONDS"
scales="$BENCH_SCALES"
post_modes="$BENCH_POST_MODES"
repeats="$BENCH_REPEATS"
warmup_frames="$BENCH_WARMUP_FRAMES"
lut_profile="$BENCH_LUT_PROFILE"
results_dir=""

run_tests=1
test_only=0
assume_yes=0
deflection_lut=""
material_lut=""

usage() {
  cat <<'EOF'
Usage: bash tools/run_vulkan_benchmarks.sh [options]

Options:
  --output NAME              XRandR output (default HDMI-A-0)
  --seconds N                Duration per benchmark variant, 1..300 (default 10)
  --scales "55 65 70 75 80 100"
                             Scene Render scale percentages
  --repeats N                Repetitions per scale/Post profile (default 1)
  --warmup-frames N          Samples to discard at the start of each run (default 120)
  --post-modes "minimal spatial27"
                             Post workloads to compare
  --lut-profile benchmark|production
                             Offline LUT generation profile (default benchmark)
  --deflection-lut FILE      Use an existing GARG1DLT file
  --material-lut FILE        Use an existing GARG1DMT file
  --results-dir DIR          Directory for logs, raw CSV and summaries
  --skip-tests               Skip the unit/compile test suite
  --test-only                Run unit/compile tests and stop before GPU runs
  --yes                      Do not prompt before overlaying the selected desktop output
  -h, --help                 Show this help

Default run: compile/unit tests, generate validated LUT files, then benchmark
all Scene scales with both Post profiles. The live GPU stage displays a
temporary diagnostic window over the selected output.
EOF
}

while (($#)); do
  case "$1" in
    --output) output="$2"; shift 2 ;;
    --seconds) seconds="$2"; shift 2 ;;
    --scales) scales="$2"; shift 2 ;;
    --repeats) repeats="$2"; shift 2 ;;
    --warmup-frames) warmup_frames="$2"; shift 2 ;;
    --post-modes) post_modes="$2"; shift 2 ;;
    --lut-profile) lut_profile="$2"; shift 2 ;;
    --deflection-lut) deflection_lut="$2"; shift 2 ;;
    --material-lut) material_lut="$2"; shift 2 ;;
    --results-dir) results_dir="$2"; shift 2 ;;
    --skip-tests) run_tests=0; shift ;;
    --test-only) test_only=1; shift ;;
    --yes|-y) assume_yes=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
done

[[ "$seconds" =~ ^[0-9]+$ ]] && ((seconds >= 1 && seconds <= 300)) || {
  echo "--seconds must be 1..300" >&2; exit 2;
}
[[ "$repeats" =~ ^[0-9]+$ ]] && ((repeats >= 1 && repeats <= 10)) || {
  echo "--repeats must be 1..10" >&2; exit 2;
}
[[ "$warmup_frames" =~ ^[0-9]+$ ]] || {
  echo "--warmup-frames must be a nonnegative integer" >&2; exit 2;
}
[[ "$lut_profile" == "benchmark" || "$lut_profile" == "production" ]] || {
  echo "--lut-profile must be benchmark or production" >&2; exit 2;
}
if [[ -n "$deflection_lut" || -n "$material_lut" ]]; then
  [[ -n "$deflection_lut" && -n "$material_lut" ]] || {
    echo "Supply both --deflection-lut and --material-lut." >&2; exit 2;
  }
fi

scale_list=()
for value in $scales; do
  [[ "$value" =~ ^[0-9]+$ ]] && ((value >= 1 && value <= 100)) || {
    echo "Invalid Scene scale: $value" >&2; exit 2;
  }
  scale_list+=("$value")
done
(( ${#scale_list[@]} > 0 )) || { echo "No Scene scales supplied." >&2; exit 2; }

post_list=()
for value in $post_modes; do
  [[ "$value" == "minimal" || "$value" == "spatial27" ]] || {
    echo "Unknown Post profile: $value" >&2; exit 2;
  }
  post_list+=("$value")
done
(( ${#post_list[@]} > 0 )) || { echo "No Post profiles supplied." >&2; exit 2; }

require_tools() {
  local tool
  for tool in python3 c++ glslangValidator spirv-val; do
    command -v "$tool" >/dev/null 2>&1 || {
      echo "Required tool missing: $tool" >&2; return 1;
    }
  done
}

run_test_suite() {
  echo "=== Python reference math tests ==="
  python3 -m unittest discover -s "$repo_root/tools/tests" -v
  bash "$repo_root/tools/test_vulkan_benchmarks.sh"

  echo
  echo "=== Native and Vulkan compile/unit tests ==="
  bash "$repo_root/tools/test_lut_binary_reader.sh"
  bash "$repo_root/tools/test_vulkan_lut_textures.sh"
  bash "$repo_root/tools/test_vulkan_scene_targets_math.sh"
  bash "$repo_root/tools/test_xlib_platform.sh"
  bash "$repo_root/tools/test_vulkan_xlib.sh"
  bash "$repo_root/tools/test_vulkan_present.sh"
  bash "$repo_root/tools/test_vulkan_frame_loop.sh"
  bash "$repo_root/tools/test_vulkan_scene_probe.sh"

  if command -v xmake >/dev/null 2>&1; then
    echo
    echo "=== xmake shader validation ==="
    xmake -y validate-shaders
    if command -v cppcheck >/dev/null 2>&1; then
      echo
      echo "=== xmake static analysis ==="
      xmake check
    else
      echo "[SKIP] xmake check: cppcheck is not installed."
    fi
  else
    echo "[SKIP] xmake targets: xmake is not installed."
  fi
}

require_tools
if ((run_tests)); then
  run_test_suite
fi
if ((test_only)); then
  echo
  echo "Test-only run complete. No desktop overlay or GPU benchmark was started."
  exit 0
fi

if [[ -z "$results_dir" ]]; then
  results_dir="$BENCH_RESULT_ROOT/gargantua-vulkan-bench-$(date +%Y%m%d-%H%M%S)"
fi
mkdir -p "$results_dir"/{build,lut,logs,raw}
results_dir="$(cd "$results_dir" && pwd)"
build_dir="$(mktemp -d "${TMPDIR:-/tmp}/gargantua-vulkan-bench.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

if [[ -z "$deflection_lut" ]]; then
  deflection_lut="$results_dir/lut/schwarzschild_deflection.g1d"
  material_lut="$results_dir/lut/disk_material.g1d"
  if [[ "$lut_profile" == "benchmark" ]]; then
    echo "=== Generate benchmark-resolution binary LUTs ==="
    python3 "$repo_root/tools/generate_deflection_lut.py" \
      --output "$deflection_lut" --mass 0.45 --observer-radius "$BENCH_OBSERVER_RADIUS" \
      --count 1024 --steps 512
    python3 "$repo_root/tools/generate_disk_material_lut.py" \
      --output "$material_lut" --count 64 --angles 64 --phases 32
  else
    echo "=== Generate production-default binary LUTs ==="
    python3 "$repo_root/tools/generate_deflection_lut.py" \
      --output "$deflection_lut" --mass 0.45 --observer-radius "$BENCH_OBSERVER_RADIUS"
    python3 "$repo_root/tools/generate_disk_material_lut.py" \
      --output "$material_lut"
  fi
else
  [[ -f "$deflection_lut" && -f "$material_lut" ]] || {
    echo "A supplied LUT file does not exist." >&2; exit 2;
  }
fi

if ! command -v xrandr >/dev/null 2>&1 ||
   ! xrandr --query | grep -Eq "^$output[[:space:]]+connected"; then
  echo "XRandR output is not connected: $output" >&2
  echo "Available outputs:" >&2
  xrandr --query 2>/dev/null | sed -n 's/^\([^ ]*\) connected.*/  \1/p' >&2 || true
  exit 2
fi

echo
echo "=== Build SPIR-V benchmark variants ==="
glslangValidator -V --target-env vulkan1.2 \
  -I"$repo_root/src" -I"$repo_root/scene/shaders/singularity" \
  "$repo_root/tools/tests/shaders/scene_render_descriptor_probe.vert" \
  -o "$build_dir/scene.vert.spv"
glslangValidator -V --target-env vulkan1.2 \
  -I"$repo_root/src" -I"$repo_root/scene/shaders/singularity" \
  "$repo_root/scene/shaders/singularity/scene_analytic.frag" \
  -o "$build_dir/scene_analytic.frag.spv"
glslangValidator -V --target-env vulkan1.2 \
  "$repo_root/tools/tests/shaders/post_probe.frag" \
  -o "$build_dir/post_minimal.frag.spv"
glslangValidator -V --target-env vulkan1.2 \
  "$repo_root/tools/tests/shaders/post_probe_spatial.frag" \
  -o "$build_dir/post_spatial27.frag.spv"
for spv in "$build_dir"/*.spv; do
  spirv-val --target-env vulkan1.2 "$spv"
done

echo
echo "=== Build timestamp-enabled benchmark harness ==="
"${CXX:-c++}" -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic \
  -I"$repo_root/src" \
  "$repo_root/tests/vulkan_scene_probe_smoke.cpp" \
  "$repo_root/src/app/platform/x11_platform/xlib_platform.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_context.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_presenter.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_lut_textures.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_scene_descriptors.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_post_descriptors.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_scene_probe_pipeline.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_scene_render_targets.cpp" \
  "$repo_root/src/app/graphics/vulkan/lut_binary.cpp" \
  -o "$build_dir/vulkan_scene_bench" -lX11 -lXrandr -lvulkan

cat > "$results_dir/benchmark_manifest.txt" <<EOF
created=$(date --iso-8601=seconds)
repo=$(git -C "$repo_root" rev-parse --short HEAD 2>/dev/null || echo unknown)
branch=$(git -C "$repo_root" branch --show-current 2>/dev/null || echo unknown)
output=$output
seconds_per_variant=$seconds
scene_scales=${scale_list[*]}
post_profiles=${post_list[*]}
repeats=$repeats
warmup_frames_discarded=$warmup_frames
lut_profile=$lut_profile
observer_radius=$BENCH_OBSERVER_RADIUS
deflection_lut=$deflection_lut
material_lut=$material_lut
EOF
{
  echo "=== uname ==="
  uname -a
  echo
  echo "=== Vulkan summary ==="
  if command -v vulkaninfo >/dev/null 2>&1; then vulkaninfo --summary 2>&1; else echo "vulkaninfo not installed"; fi
  echo
  echo "=== XRandR ==="
  xrandr --query
  echo
  echo "=== GPU PCI device ==="
  if command -v lspci >/dev/null 2>&1; then lspci -nn | grep -Ei 'VGA|Display|3D controller' || true; fi
} > "$results_dir/system_info.txt"

run_count=$(( ${#scale_list[@]} * ${#post_list[@]} * repeats ))
total_seconds=$((run_count * seconds))
echo
echo "=== Benchmark plan ==="
echo "Output: $output"
echo "Runs: $run_count (${#scale_list[@]} Scene scales × ${#post_list[@]} Post profiles × $repeats)"
echo "Live time: about $total_seconds seconds, plus startup/teardown"
echo "Scene scales: ${scale_list[*]}%"
echo "Post profiles: ${post_list[*]}"
echo "Results: $results_dir"
echo
echo "WARNING: each GPU run creates a temporary window over $output."
echo "Post 'spatial27' is a synthetic 27-fetch workload, not final production Post."
echo "The Scene output is a diagnostic analytic shader, not final visual acceptance."
if ((!assume_yes)); then
  [[ -t 0 ]] || {
    echo "Non-interactive execution requires --yes after reviewing the overlay warning." >&2
    exit 2
  }
  read -r -p "Start the GPU benchmark sweep? [y/N] " answer
  [[ "$answer" == "y" || "$answer" == "Y" || "$answer" == "yes" || "$answer" == "YES" ]] || {
    echo "GPU benchmark cancelled. Tests and LUT generation completed; outputs are in $results_dir."
    exit 0
  }
fi

run_index=0
for ((repeat=1; repeat<=repeats; ++repeat)); do
  current_scales=("${scale_list[@]}")
  if ((repeat % 2 == 0)); then
    current_scales=()
    for ((i=${#scale_list[@]}-1; i>=0; --i)); do current_scales+=("${scale_list[i]}"); done
  fi
  for scale in "${current_scales[@]}"; do
    for post in "${post_list[@]}"; do
      run_index=$((run_index + 1))
      post_spv="$build_dir/post_minimal.frag.spv"
      [[ "$post" == "spatial27" ]] && post_spv="$build_dir/post_spatial27.frag.spv"
      csv="$results_dir/raw/scale_${scale}_post_${post}_rep${repeat}.csv"
      log="$results_dir/logs/scale_${scale}_post_${post}_rep${repeat}.log"

      echo
      echo "[$run_index/$run_count] Scene ${scale}% / Post ${post} / repeat ${repeat}"
      "$build_dir/vulkan_scene_bench" \
        --seconds "$seconds" --output "$output" \
        --scene-scale "$scale" --warmup-frames "$warmup_frames" \
        --vert-spv "$build_dir/scene.vert.spv" \
        --frag-spv "$build_dir/scene_analytic.frag.spv" \
        --post-frag-spv "$post_spv" \
        --deflection-lut "$deflection_lut" \
        --material-lut "$material_lut" \
        --timings-csv "$csv" > "$log" 2>&1 || {
          cat "$log"
          echo "Benchmark failed at Scene ${scale}% / Post ${post}." >&2
          exit 1
        }
      grep -E 'Vulkan device:|Created [0-9]+ per-frame|GPU timestamps:|Presented frames:|GPU timestamp samples:|validation errors:|validation warnings:|probe: passed' "$log" || tail -n 12 "$log"
      [[ -s "$csv" ]] || {
        echo "No timestamp CSV was written: $csv" >&2; exit 1;
      }
    done
  done
done

echo
echo "=== Summarize timestamp results (discard first $warmup_frames frames per run) ==="
python3 "$repo_root/tools/summarize_vulkan_benchmarks.py" \
  --results-dir "$results_dir/raw" --warmup-frames "$warmup_frames" \
  > "$results_dir/summary_console.txt"
mv "$results_dir/raw/benchmark_summary.csv" "$results_dir/benchmark_summary.csv"
mv "$results_dir/raw/benchmark_summary.json" "$results_dir/benchmark_summary.json"
mv "$results_dir/raw/benchmark_summary.md" "$results_dir/benchmark_summary.md"
cat "$results_dir/summary_console.txt"

echo
echo "Benchmark completed."
echo "Results directory: $results_dir"
echo "Markdown report:   $results_dir/benchmark_summary.md"
