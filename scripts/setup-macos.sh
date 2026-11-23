#!/usr/bin/env bash

set -euo pipefail

# ------------------------------------------
# Initial parkere macOS setup
# ------------------------------------------

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VCPKG_DIR="$ROOT/third_party/vcpkg"
BUILD_DIR="$ROOT/build/macos"

# Allow the user to override Qt:
#
#   QT_DIR="/Users/me/Qt/6.12.1/macos" ./scripts/setup.sh
#
QT_DIR="${QT_DIR:-}"

error() {
    echo
    echo "ERROR: $1"
    echo
    exit 1
}

info() {
    echo
    echo "==> $1"
}

ok() {
    echo " OK $1"
}

# ------------------------------------------
# Platform check
# ------------------------------------------

if [[ "$(uname -s)" != "Darwin" ]]; then
    error "setup-macos.sh can only be run on macOS."
fi

ARCH="$(uname -m)"

case "$ARCH" in
    arm64)
        VCPKG_TARGET_TRIPLET="arm64-osx"
        ;;
    x86_64)
        VCPKG_TARGET_TRIPLET="x64-osx"
        ;;
    *)
        error "Unsupported macOS architecture: $ARCH"
        ;;
esac

info "Platform: macOS"
echo " Architecture: $ARCH"
echo " vcpkg triplet: $VCPKG_TARGET_TRIPLET"
echo " Build directory: $BUILD_DIR"

# ------------------------------------------
# Check required build tools
# ------------------------------------------

info "Checking required build tools..."

required_tools=(
    git
    cmake
    ninja
    c++
)

for tool in "${required_tools[@]}"; do
    if command -v "$tool" >/dev/null 2>&1; then
        ok "$tool found: $(command -v "$tool")"
    else
        error "Required tool '$tool' was not found."
    fi
done

# ------------------------------------------
# Check Apple developer tools
# ------------------------------------------

info "Checking Apple developer tools..."

if ! xcode-select -p >/dev/null 2>&1; then
    error "Xcode Command Line Tools are not installed.

Install them with:

    xcode-select --install
"
fi

ok "Xcode Command Line Tools found: $(xcode-select -p)"

# ------------------------------------------
# Detect Qt
# ------------------------------------------

info "Checking Qt..."

if [[ -z "$QT_DIR" ]]; then
    QT_ROOT="$HOME/Qt"

    if [[ ! -d "$QT_ROOT" ]]; then
        error "Qt installation directory was not found:

    $QT_ROOT

Install Qt using the Qt Online Installer, then either install it
under ~/Qt or specify QT_DIR manually."
    fi

    # Find installed macOS Qt kits.
    mapfile -t qt_candidates < <(
        find "$QT_ROOT" \
            -mindepth 2 \
            -maxdepth 2 \
            -type f \
            -path "*/macos/lib/cmake/Qt6/Qt6Config.cmake" \
            -print 2>/dev/null |
        sed 's#/lib/cmake/Qt6/Qt6Config.cmake$##' |
        sort -V
    )

    if [[ ${#qt_candidates[@]} -eq 0 ]]; then
        error "No macOS Qt installation was found under:

    $QT_ROOT

Expected something like:

    ~/Qt/6.12.1/macos/
"
    fi

    # Use the newest discovered Qt installation.
    QT_DIR="${qt_candidates[${#qt_candidates[@]}-1]}"
fi

if [[ ! -f "$QT_DIR/lib/cmake/Qt6/Qt6Config.cmake" ]]; then
    error "Qt6 was not found at:

    $QT_DIR

QT_DIR must point to the Qt kit root, for example:

    ~/Qt/6.12.1/macos/
"
fi

ok "Qt6 found: $QT_DIR"

# ------------------------------------------
# Check required Qt modules
# ------------------------------------------

info "Checking required Qt6 modules..."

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
        ok "Qt6${module}"
    else
        error "Required Qt module Qt6${module} was not found.

Expected:

    $config

Please install the corresponding Qt module."
    fi
done

# ------------------------------------------
# Check vcpkg
# ------------------------------------------

info "Checking vcpkg..."

if [[ ! -d "$VCPKG_DIR" ]]; then
    echo " vcpkg not found. Cloning..."

    git clone \
        https://github.com/microsoft/vcpkg.git \
        "$VCPKG_DIR"
fi

if [[ ! -x "$VCPKG_DIR/vcpkg" ]]; then
    echo " Bootstrapping vcpkg..."

    "$VCPKG_DIR/bootstrap-vcpkg.sh" \
        -disableMetrics
fi

if [[ ! -x "$VCPKG_DIR/vcpkg" ]]; then
    error "vcpkg bootstrap failed."
fi

ok "vcpkg: $VCPKG_DIR/vcpkg"

# ------------------------------------------
# Configure CMake
# ------------------------------------------

info "Configuring CMake..."

cmake \
    -S "$ROOT" \
    -B "$BUILD_DIR" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_DIR/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET="$VCPKG_TARGET_TRIPLET"

# ------------------------------------------
# Build
# ------------------------------------------

info "Building Parkere..."

cmake --build "$BUILD_DIR" --parallel

# ------------------------------------------
# Finished
# ------------------------------------------

echo
echo "=========================================="
echo " Parkere macOS setup complete"
echo "=========================================="
echo
echo "Build directory:"
echo "  $BUILD_DIR"
echo
echo "Qt:"
echo "  $QT_DIR"
echo
echo "Architecture:"
echo "  $ARCH"
echo
echo "vcpkg triplet:"
echo "  $VCPKG_TARGET_TRIPLET"
echo
echo "Run:"
echo "  cmake --build \"$BUILD_DIR\" --parallel"
echo