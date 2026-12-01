#!/usr/bin/env python3
"""Summarize timestamp CSVs produced by run_vulkan_benchmarks.sh."""
from __future__ import annotations

import argparse
import csv
import json
import math
import statistics
from collections import defaultdict
from pathlib import Path


def percentile(values: list[float], fraction: float) -> float:
    ordered = sorted(values)
    index = max(0, math.ceil(fraction * len(ordered)) - 1)
    return ordered[index]


def stats(values: list[float]) -> dict[str, float | int]:
    if not values:
        raise ValueError("cannot summarize an empty sample set")
    return {
        "count": len(values),
        "median_ms": statistics.median(values),
        "p95_ms": percentile(values, 0.95),
        "max_ms": max(values),
        "mean_ms": statistics.fmean(values),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results-dir", required=True, type=Path)
    parser.add_argument("--warmup-frames", required=True, type=int)
    args = parser.parse_args()

    grouped: dict[tuple[int, str], dict[str, list[float]]] = defaultdict(
        lambda: {"scene": [], "post": [], "combined": []}
    )
    repeats: dict[tuple[int, str], int] = defaultdict(int)
    csv_paths = sorted(args.results_dir.glob("scale_*_post_*_rep*.csv"))
    for csv_path in csv_paths:
        parts = csv_path.stem.split("_")
        # scale_75_post_spatial27_rep1
        if len(parts) != 5 or parts[0] != "scale" or parts[2] != "post":
            continue
        scale = int(parts[1])
        post_mode = parts[3]
        key = (scale, post_mode)
        repeats[key] += 1
        with csv_path.open(newline="", encoding="utf-8") as handle:
            reader = csv.DictReader(handle)
            required = {"frame", "scene_ms", "post_ms"}
            if not reader.fieldnames or not required.issubset(reader.fieldnames):
                raise ValueError(f"{csv_path}: missing columns {sorted(required)}")
            for row in reader:
                if int(row["frame"]) <= args.warmup_frames:
                    continue
                scene_ms = float(row["scene_ms"])
                post_ms = float(row["post_ms"])
                if math.isfinite(scene_ms) and math.isfinite(post_ms):
                    grouped[key]["scene"].append(scene_ms)
                    grouped[key]["post"].append(post_ms)
                    grouped[key]["combined"].append(scene_ms + post_ms)

    if not grouped:
        raise SystemExit(
            "No valid timestamp samples found after warm-up. Check GPU timestamp support "
            "and the raw CSV files."
        )

    rows = []
    for (scale, post_mode), buckets in sorted(grouped.items()):
        scene = stats(buckets["scene"])
        post = stats(buckets["post"])
        combined = stats(buckets["combined"])
        rows.append({
            "scene_scale_percent": scale,
            "post_profile": post_mode,
            "repeats": repeats[(scale, post_mode)],
            "samples": scene["count"],
            "scene_median_ms": scene["median_ms"],
            "scene_p95_ms": scene["p95_ms"],
            "scene_max_ms": scene["max_ms"],
            "post_median_ms": post["median_ms"],
            "post_p95_ms": post["p95_ms"],
            "post_max_ms": post["max_ms"],
            "combined_median_ms": combined["median_ms"],
            "combined_p95_ms": combined["p95_ms"],
            "combined_max_ms": combined["max_ms"],
        })

    csv_out = args.results_dir / "benchmark_summary.csv"
    with csv_out.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)

    json_out = args.results_dir / "benchmark_summary.json"
    json_out.write_text(json.dumps({
        "warmup_frames_discarded": args.warmup_frames,
        "rows": rows,
        "notes": [
            "GPU times are Vulkan timestamp intervals for Scene and Post command ranges.",
            "Post spatial27 is a synthetic fixed-cost profile with 27 texture samples, not the final production Post shader.",
            "The Scene shader remains a diagnostic analytic path; these results are not final visual acceptance."
        ]
    }, indent=2) + "\n", encoding="utf-8")

    md_lines = [
        "# GARGANTUA-Δ9 Vulkan benchmark",
        "",
        f"Warm-up frames discarded: {args.warmup_frames}",
        "",
        "| Scene scale | Post profile | Samples | Scene median / P95 / max (ms) | Post median / P95 / max (ms) | Combined median / P95 / max (ms) |",
        "|---:|---|---:|---:|---:|---:|",
    ]
    for row in rows:
        md_lines.append(
            f"| {row['scene_scale_percent']}% | {row['post_profile']} | {row['samples']} | "
            f"{row['scene_median_ms']:.4f} / {row['scene_p95_ms']:.4f} / {row['scene_max_ms']:.4f} | "
            f"{row['post_median_ms']:.4f} / {row['post_p95_ms']:.4f} / {row['post_max_ms']:.4f} | "
            f"{row['combined_median_ms']:.4f} / {row['combined_p95_ms']:.4f} / {row['combined_max_ms']:.4f} |"
        )
    md_lines.extend([
        "",
        "## Interpretation",
        "",
        "- Scene scale changes the pixel workload of the analytic Scene pass; Post remains at full swapchain resolution.",
        "- Compare minimal and spatial27 at the same Scene scale to estimate the incremental cost of spatial Post sampling.",
        "- spatial27 models the legacy pass's 3 chromatic + 8 glow + 16 anamorphic texture samples. It is not the final production Post implementation.",
        "- These timings describe this diagnostic shader and generated LUT profile only. They are not final-scene performance or visual acceptance.",
        "",
        "Raw per-frame data is stored in the scale_*_post_*_rep*.csv files.",
    ])
    md_out = args.results_dir / "benchmark_summary.md"
    md_out.write_text("\n".join(md_lines) + "\n", encoding="utf-8")

    print(f"CSV:      {csv_out}")
    print(f"JSON:     {json_out}")
    print(f"Markdown: {md_out}")
    print("")
    print("| Scale | Post | Samples | Scene median ms | Post median ms | Combined P95 ms |")
    print("|---:|---|---:|---:|---:|---:|")
    for row in rows:
        print(
            f"| {row['scene_scale_percent']}% | {row['post_profile']} | {row['samples']} | "
            f"{row['scene_median_ms']:.4f} | {row['post_median_ms']:.4f} | "
            f"{row['combined_p95_ms']:.4f} |"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
