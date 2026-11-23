#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

case "$(uname -s)" in
    Darwin)
        exec "$ROOT/scripts/setup-macos.sh"
        ;;
    Linux)
        # Continue with the existing Linux setup below.
        ;;
    *)
        echo "ERROR: Unsupported operating system: $(uname -s)"
        exit 1
        ;;
esac


VCPKG_DIR="$ROOT/third_party/vcpkg"
BUILD_DIR="$ROOT/build/linux"

# Allow:
#   QT_DIR=/some/path ./scripts/setup.sh
#
# Otherwise automatically use the normal Qt Online Installer location.
QT_DIR="${QT_DIR:-$HOME/Qt/6.12.1/gcc_64}"

echo "==> Platform: linux"
echo "==> Build directory: $BUILD_DIR"
echo "==> Qt directory: $QT_DIR"
echo

# ------------------------------------------------------------
# Helpers
# ------------------------------------------------------------

error() {
    echo
    echo "ERROR: $*" >&2
    exit 1
}

command_exists() {
    command -v "$1" >/dev/null 2>&1
}

# ------------------------------------------------------------
# Build tools
# ------------------------------------------------------------

echo "==> Checking required build tools..."

for tool in git cmake ninja c++ pkg-config; do
    if command_exists "$tool"; then
        echo " OK $tool found: $(command -v "$tool")"
    else
        error "$tool was not found.

Please install it before running this script."
    fi
done

echo

# ------------------------------------------------------------
# Qt
# ------------------------------------------------------------

echo "==> Checking Qt..."

if [[ ! -d "$QT_DIR" ]]; then
    error "Qt directory does not exist:

  $QT_DIR

Install Qt 6.5 or newer with:

  Qt 6.x
  Desktop gcc 64-bit
  Qt Location
  Qt Positioning

Or specify the installation manually:

  QT_DIR=/path/to/Qt/6.x.x/gcc_64 ./scripts/setup.sh"
fi

QT_CONFIG="$QT_DIR/lib/cmake/Qt6/Qt6Config.cmake"

if [[ ! -f "$QT_CONFIG" ]]; then
    error "Qt 6 was not found at:

  $QT_DIR

Expected:

  $QT_CONFIG

Check that QT_DIR points to the Qt kit directory, for example:

  $HOME/Qt/6.12.1/gcc_64"
fi

echo " OK Qt6 found: $QT_DIR"

# ------------------------------------------------------------
# Required Qt modules
# ------------------------------------------------------------

echo "==> Checking required Qt modules..."

required_modules=(
    Core
    Gui
    Qml
    Quick
    Location
    Positioning
)

for module in "${required_modules[@]}"; do
    config="$QT_DIR/lib/cmake/Qt6${module}/Qt6${module}Config.cmake"

    if [[ -f "$config" ]]; then
        echo " OK Qt6${module}"
    else
        error "Required Qt module Qt6${module} was not found.

Expected:

  $config

Your Qt installation may be missing this module."
    fi
done

echo

# ------------------------------------------------------------
# vcpkg
# ------------------------------------------------------------

echo "==> Checking vcpkg..."

if [[ ! -d "$VCPKG_DIR" ]]; then
    echo " vcpkg not found. Cloning..."

    mkdir -p "$(dirname "$VCPKG_DIR")"

    git clone \
        https://github.com/microsoft/vcpkg.git \
        "$VCPKG_DIR"
fi

if [[ ! -x "$VCPKG_DIR/vcpkg" ]]; then
    echo " Bootstrapping vcpkg..."

    "$VCPKG_DIR/bootstrap-vcpkg.sh" \
        -disableMetrics
fi

echo " OK vcpkg: $VCPKG_DIR/vcpkg"

# ------------------------------------------------------------
# Configure
# ------------------------------------------------------------

echo
echo "==> Configuring CMake..."

mkdir -p "$BUILD_DIR"

cmake \
    -S "$ROOT" \
    -B "$BUILD_DIR" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_DIR/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET=x64-linux

# ------------------------------------------------------------
# Build
# ------------------------------------------------------------

echo
echo "==> Building..."

cmake \
    --build "$BUILD_DIR" \
    --parallel

# ------------------------------------------------------------
# Done
# ------------------------------------------------------------

echo
echo "========================================"
echo " Parkere build completed successfully"
echo "========================================"
echo
echo "Executable/output:"
echo "  $BUILD_DIR"
echo