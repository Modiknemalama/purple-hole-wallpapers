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
build_dir="$(mktemp -d "$tmp_root/purple-hole-lut-reader.XXXXXX")"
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
  "$repo_root/tests/lut_binary_reader.cpp" \
  "$repo_root/src/app/graphics/vulkan/lut_binary.cpp" \
  -o "$build_dir/lut_binary_reader"

"$build_dir/lut_binary_reader"
