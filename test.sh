#!/usr/bin/env bash
set -eu

# ビルドディレクトリは第1引数で指定できる（省略時は build）。
# 例: bash build.sh static && bash test.sh build_static
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
BUILD_DIR=${1:-build}
shift || true
case "$BUILD_DIR" in
  /*) ;;
  *) BUILD_DIR="$SCRIPT_DIR/$BUILD_DIR" ;;
esac
ctest --test-dir "$BUILD_DIR" -V "$@"
