#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "\${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="$(mktemp -d "\${TMPDIR:-/tmp}/purple-hole-xlib-tests.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

cxx="\${CXX:-c++}"

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic \
  -I"$repo_root/src" \
  "$repo_root/tests/xlib_platform_test.cpp" \
  "$repo_root/src/app/platform/x11_platform/xlib_platform.cpp" \
  -o "$build_dir/xlib_platform_tests" \
  -lX11 -lXrandr

"$cxx" -std=c++20 -Wall -Wextra -Wpedantic \
  -I"$repo_root/src" \
  "$repo_root/tests/xlib_window_smoke.cpp" \
  "$repo_root/src/app/platform/x11_platform/xlib_platform.cpp" \
  -o "$build_dir/xlib_window_smoke" \
  -lX11 -lXrandr

"$build_dir/xlib_platform_tests"
echo "Xlib window smoke harness: compiled (live X11 test is opt-in)."

case "\${1:-}" in
  "")
    ;;
  --window-smoke)
    shift
    if (($# == 0)); then
      echo "Usage: bash tools/test_xlib_platform.sh --window-smoke --seconds 5 [--output HDMI-A-0]" >&2
      exit 2
    fi
    echo
    echo "WARNING: the smoke test maps a temporary black desktop window over the selected output."
    echo "It closes automatically after the required 1-30 second timeout."
    "$build_dir/xlib_window_smoke" "$@"
    ;;
  *)
    echo "Unknown option: $1" >&2
    echo "Usage: bash tools/test_xlib_platform.sh [--window-smoke --seconds 5 [--output HDMI-A-0]]" >&2
    exit 2
    ;;
esac
