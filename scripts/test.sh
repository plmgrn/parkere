#!/usr/bin/env bash

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

case "$(uname -s)" in
    Linux)
        PLATFORM="linux"
        BUILD_DIR="$ROOT/build/linux"
        VCPKG_TRIPLET="x64-linux"
        ;;

    Darwin)
        PLATFORM="macos"
        BUILD_DIR="$ROOT/build/macos"

        case "$(uname -m)" in
            arm64)
                VCPKG_TRIPLET="arm64-osx"
                ;;
            x86_64)
                VCPKG_TRIPLET="x64-osx"
                ;;
            *)
                echo "ERROR: Unsupported macOS architecture"
                exit 1
                ;;
        esac
        ;;

    *)
        echo "ERROR: Unsupported operating system: $(uname -s)"
        exit 1
        ;;
esac

VCPKG_DIR="$ROOT/third_party/vcpkg"

echo "==> Platform: $PLATFORM"
echo "==> Build directory: $BUILD_DIR"
echo "==> vcpkg triplet: $VCPKG_TRIPLET"

cmake \
    -S "$ROOT" \
    -B "$BUILD_DIR" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPARKERE_BUILD_TESTS=ON \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_DIR/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET="$VCPKG_TRIPLET"

echo
echo "==> Building Parkere and tests..."

cmake --build "$BUILD_DIR" --parallel

echo
echo "==> Running tests..."

ctest \
    --test-dir "$BUILD_DIR" \
    --output-on-failure