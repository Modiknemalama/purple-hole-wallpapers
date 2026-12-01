#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "$0")/.." && pwd)"
bash -n "$repo_root/tools/run_vulkan_benchmarks.sh"
bash -n "$repo_root/tools/vulkan_benchmark_profile.env"
python3 -m py_compile "$repo_root/tools/summarize_vulkan_benchmarks.py"
grep -Fq "xmake validate-shaders" "$repo_root/tools/run_vulkan_benchmarks.sh"
if grep -Fq "xmake -y validate-shaders" "$repo_root/tools/run_vulkan_benchmarks.sh"; then
  echo "Benchmark runner must invoke xmake tasks without the -y target prefix." >&2
  exit 1
fi

tmp_dir="$(mktemp -d /tmp/gargantua-bench-report-test.XXXXXX)"
trap 'rm -rf "$tmp_dir"' EXIT

cat > "$tmp_dir/scale_55_post_minimal_rep1.csv" <<'CSV'
frame,scene_ms,post_ms
1,9.0,9.0
2,0.10,0.20
3,0.20,0.30
4,0.30,0.40
CSV

python3 "$repo_root/tools/summarize_vulkan_benchmarks.py" \
  --results-dir "$tmp_dir" --warmup-frames 1 > /dev/null

python3 - "$tmp_dir/benchmark_summary.json" <<'PY'
import json
import math
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    report = json.load(handle)

assert report["warmup_frames_discarded"] == 1
assert len(report["rows"]) == 1
row = report["rows"][0]
assert row["scene_scale_percent"] == 55
assert row["post_profile"] == "minimal"
assert row["samples"] == 3
assert row["repeats"] == 1
assert math.isclose(row["scene_median_ms"], 0.20, rel_tol=0.0, abs_tol=1.0e-9)
assert math.isclose(row["scene_p95_ms"], 0.30, rel_tol=0.0, abs_tol=1.0e-9)
assert math.isclose(row["post_median_ms"], 0.30, rel_tol=0.0, abs_tol=1.0e-9)
assert math.isclose(row["combined_median_ms"], 0.50, rel_tol=0.0, abs_tol=1.0e-9)
PY

echo "Vulkan benchmark runner/report tests: passed."
