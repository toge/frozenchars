#!/usr/bin/env bash
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
BUILD_DIR="$SCRIPT_DIR/build"
TRIPLET_SUFFIX=""
if [ "$#" -ne 0 ] && [ "$1" = "static" ]; then
    BUILD_DIR="$SCRIPT_DIR/build_static"
    TRIPLET_SUFFIX="-static"
fi

ARCH_FLAGS=""
case "$(uname -m)" in
    aarch64)
        ARCH_FLAGS="-O3 -mcpu=native"
        default_triplet="arm64-linux${TRIPLET_SUFFIX}"
        ;;
    x86_64)
        ARCH_FLAGS="-O3 -march=native"
        default_triplet="x64-linux${TRIPLET_SUFFIX}"
        ;;
    *)
        if [ -z "${VCPKG_TARGET_TRIPLET:-}" ]; then
            printf '%s\n' "unsupported architecture: $(uname -m) (set VCPKG_TARGET_TRIPLET explicitly)" >&2
            exit 1
        fi
        default_triplet="$VCPKG_TARGET_TRIPLET"
        ;;
esac
: "${VCPKG_TARGET_TRIPLET:=$default_triplet}"
if [ -n "$ARCH_FLAGS" ]; then
    CXXFLAGS="$ARCH_FLAGS${CXXFLAGS:+ $CXXFLAGS}"
    CFLAGS="$ARCH_FLAGS${CFLAGS:+ $CFLAGS}"
    export CXXFLAGS CFLAGS
fi

VCPKG_ROOT=${VCPKG_ROOT:-"$HOME/vm/vcpkg"}
if [ ! -d "$VCPKG_ROOT" ]; then
    printf '%s\n' "VCPKG_ROOT does not exist: $VCPKG_ROOT" >&2
    exit 1
fi
VCPKG_ROOT=$(CDPATH= cd -- "$VCPKG_ROOT" && pwd -P)
export VCPKG_ROOT
export VCPKG_TARGET_TRIPLET

cmake -B "$BUILD_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET="$VCPKG_TARGET_TRIPLET" \
    -DVCPKG_OVERLAY_TRIPLETS="$SCRIPT_DIR/triplets" \
    -DCMAKE_BUILD_TYPE=Release \
    -S "$SCRIPT_DIR"
cmake --build "$BUILD_DIR" --verbose --parallel
