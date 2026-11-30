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
build_dir="$(mktemp -d "$tmp_root/purple-hole-vulkan-present.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

cxx=c++
if printenv CXX >/dev/null 2>&1; then
  candidate="$(printenv CXX)"
  if [[ -n "$candidate" ]]; then
    cxx="$candidate"
  fi
fi

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic \
  -I"$repo_root/src" \
  "$repo_root/tests/vulkan_present_smoke.cpp" \
  "$repo_root/src/app/platform/x11_platform/xlib_platform.cpp" \
  "$repo_root/src/app/graphics/vulkan/vulkan_context.cpp" \
  -o "$build_dir/vulkan_present_smoke" \
  -lX11 -lXrandr -lvulkan

echo "Vulkan swapchain present smoke harness: compiled (live presentation is opt-in)."

if (($# > 0)); then
  echo
  echo "WARNING: the live smoke test maps a temporary desktop window over the selected output."
  echo "It presents a solid dark-purple frame and closes automatically after the required 1-30 second timeout."
  "$build_dir/vulkan_present_smoke" "$@"
fi
