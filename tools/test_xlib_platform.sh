#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="$(mktemp -d "${TMPDIR:-/tmp}/purple-hole-xlib-tests.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

cxx="${CXX:-c++}"

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic \
  -I"$repo_root/src" \
  "$repo_root/tests/xlib_platform_test.cpp" \
  "$repo_root/src/app/platform/x11_platform/xlib_platform.cpp" \
  -o "$build_dir/xlib_platform_tests" \
  -lX11 -lXrandr

"$build_dir/xlib_platform_tests"
