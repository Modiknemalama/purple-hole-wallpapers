#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "$0")/.." && pwd)"

tmp_root=/tmp
if printenv TMPDIR >/dev/null 2>&1; then
  candidate="$(printenv TMPDIR)"
  if [[ -n "$candidate" ]]; then
    tmp_root="$candidate"
  fi
fi
build_dir="$(mktemp -d "$tmp_root/purple-hole-vulkan-scene-probe.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

cxx=c++
if printenv CXX >/dev/null 2>&1; then
  candidate="$(printenv CXX)"
  if [[ -n "$candidate" ]]; then
    cxx="$candidate"
  fi
fi

for tool in glslangValidator spirv-val; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Required tool not found: $tool" >&2
    exit 1
  fi
done

glslangValidator -V --target-env vulkan1.2 \
  -I"$repo_root/src" -I"$repo_root/scene/shaders/singularity" \
  "$repo_root/tools/tests/shaders/scene_render_descriptor_probe.vert" \
  -o "$build_dir/scene_probe.vert.spv"
glslangValidator -V --target-env vulkan1.2 \
  -I"$repo_root/src" -I"$repo_root/scene/shaders/singularity" \
  "$repo_root/tools/tests/shaders/scene_render_descriptor_probe.frag" \
  -o "$build_dir/scene_probe.frag.spv"
spirv-val --target-env vulkan1.2 "$build_dir/scene_probe.vert.spv"
spirv-val --target-env vulkan1.2 "$build_dir/scene_probe.frag.spv"
glslangValidator -V --target-env vulkan1.2 \
  -I"$repo_root/src" -I"$repo_root/scene/shaders/singularity" \
  "$repo_root/scene/shaders/singularity/scene_analytic.frag" \
  -o "$build_dir/scene_analytic.frag.spv"
spirv-val --target-env vulkan1.2 "$build_dir/scene_analytic.frag.spv"
glslangValidator -V --target-env vulkan1.2 \
  "$repo_root/tools/tests/shaders/post_probe.frag" \
  -o "$build_dir/post_probe.frag.spv"
spirv-val --target-env vulkan1.2 "$build_dir/post_probe.frag.spv"
glslangValidator -V --target-env vulkan1.2 \
  "$repo_root/tools/tests/shaders/post_probe_spatial.frag" \
  -o "$build_dir/post_probe_spatial.frag.spv"
spirv-val --target-env vulkan1.2 "$build_dir/post_probe_spatial.frag.spv"

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic \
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
  -o "$build_dir/vulkan_scene_probe_smoke" \
  -lX11 -lXrandr -lvulkan

echo "Vulkan analytic Scene Render + Post two-pass path: compiled and SPIR-V validated."
echo "Live GPU execution is opt-in; the diagnostic two-pass shader covers the selected output."

if (($# > 0)); then
  echo
  echo "WARNING: the live probe maps a temporary desktop window over the selected output."
  echo "It renders the analytic HDR Scene pass and a separate tone-mapping Post pass."
  "$build_dir/vulkan_scene_probe_smoke" \
    --vert-spv "$build_dir/scene_probe.vert.spv" \
    --frag-spv "$build_dir/scene_analytic.frag.spv" \
    --post-frag-spv "$build_dir/post_probe.frag.spv" \
    "$@"
fi
