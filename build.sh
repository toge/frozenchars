#!/usr/bin/env bash
set -eu

BUILD_DIR=build
TRIPLET_SUFFIX=""
if [ "$#" -ne 0 ] && [ "$1" = "static" ]; then
    BUILD_DIR=build_static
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
        printf '%s\n' "unsupported architecture: $(uname -m) (set VCPKG_TARGET_TRIPLET explicitly)" >&2
        exit 1
        ;;
esac
: "${VCPKG_TARGET_TRIPLET:=$default_triplet}"
CXXFLAGS="${CXXFLAGS:+$CXXFLAGS }$ARCH_FLAGS"
CFLAGS="${CFLAGS:+$CFLAGS }$ARCH_FLAGS"
export CXXFLAGS CFLAGS

VCPKG_ROOT=${VCPKG_ROOT:-"$HOME/vm/vcpkg"}
if [ ! -d "$VCPKG_ROOT" ]; then
    printf '%s\n' "VCPKG_ROOT does not exist: $VCPKG_ROOT" >&2
    exit 1
fi
VCPKG_ROOT=$(CDPATH= cd -- "$VCPKG_ROOT" && pwd -P)
export VCPKG_ROOT
export VCPKG_OVERLAY_PORTS="$VCPKG_ROOT/ports"
export VCPKG_TARGET_TRIPLET

cmake -B "$BUILD_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -S .
cmake --build "$BUILD_DIR" --verbose --parallel
