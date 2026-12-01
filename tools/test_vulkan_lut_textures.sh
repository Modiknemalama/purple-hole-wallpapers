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
build_dir="$(mktemp -d "$tmp_root/purple-hole-vulkan-lut.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

cxx=c++
if printenv CXX >/dev/null 2>&1; then
  candidate="$(printenv CXX)"
  if [[ -n "$candidate" ]]; then
    cxx="$candidate"
  fi
fi

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic -Werror \
  -I"$repo_root/src" \
  -c "$repo_root/src/app/graphics/vulkan/vulkan_lut_textures.cpp" \
  -o "$build_dir/vulkan_lut_textures.o"

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic -Werror \
  -I"$repo_root/src" \
  -c "$repo_root/src/app/graphics/vulkan/vulkan_scene_descriptors.cpp" \
  -o "$build_dir/vulkan_scene_descriptors.o"

echo "Native Vulkan LUT uploader and Scene Render descriptors: compiled."
