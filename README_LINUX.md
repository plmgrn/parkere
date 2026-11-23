## Installation

Parkere is a Qt 6 / C++20 application built with CMake and Ninja. Dependencies are managed through vcpkg, while Qt is installed separately using the official Qt installer.

The setup scripts are intended to make a clean installation reproducible across supported platforms.

### Requirements

The following are required on all platforms:

- Git
- CMake 3.21 or newer
- Ninja
- A C++20-compatible compiler
- Qt 6.5 or newer
- Qt Core
- Qt Gui
- Qt Qml
- Qt Quick
- Qt Location
- Qt Positioning
- Internet access for the initial dependency installation

vcpkg is kept locally in `third_party/vcpkg` and is bootstrapped automatically by the setup script when necessary.



## Linux

### Required system packages

Parkere requires a C++ build environment, `pkg-config`, and OpenGL development libraries.

On Ubuntu/Debian:

```bash
sudo apt update

sudo apt install \
    git \
    cmake \
    ninja-build \
    g++ \
    pkg-config \
    libgl1-mesa-dev \
    libglu1-mesa-dev \
    mesa-common-dev \
    libegl1-mesa-dev \
    libx11-dev \
    libx11-xcb-dev \
    libxcb1-dev
```

## Qt
Install Qt using the official Qt Online Installer.

Select a Desktop GCC 64-bit Qt kit and install:
- Qt Quick
- Qt Quick Controls
- Qt Location
- Qt Positioning

A typical installation looks like:

```bash
~/Qt/6.12.1/gcc_64/
```

The important part is that the installation contains:
```bash
lib/cmake/Qt6/Qt6Config.cmake
```

And Qt modules as follows
```bash
lib/cmake/Qt6Core/
lib/cmake/Qt6Gui/
lib/cmake/Qt6Qml/
lib/cmake/Qt6Quick/
lib/cmake/Qt6Location/
lib/cmake/Qt6Positioning/
```



## First-time setup

Clone the repository:

```bash
git clone <repository-url>
cd parkere
./scripts/setup.sh
```

### Troubleshooting

If the setup script is not runnable you need to allow that with ```chmod +x scripts/setup.sh```

The setup script automatically looks for Qt in the standard Qt Online Installer location If Qt is installed somewhere else, specify it with QT_DIR:
```bash
QT_DIR="/path/to/Qt/6.x.x/gcc_64" ./scripts/setup.sh
```
Where x.x is the version installed on your machine.


## What the setup script does

`scripts/setup.sh` performs the initial project setup automatically:

1. Checks for the required build tools.
2. Detects the Qt installation.
3. Verifies that all required Qt modules are installed.
4. Clones `third_party/vcpkg` if it does not exist.
5. Bootstraps vcpkg if necessary.
6. Configures CMake using Ninja.
7. Configures the local vcpkg toolchain.
8. Installs dependencies declared in `vcpkg.json`.
9. Builds the project.

On Linux, vcpkg uses the `x64-linux` triplet.


## Development workflow

After the initial setup has completed successfully, you do **not** normally need to run `scripts/setup.sh` after every change.

Build the project with:

```bash
cmake --build build/linux --parallel
```

Which creates the build to
```bash
build/linux/
```


### Qt is not found

Check whether Qt's CMake configuration exists:

```bash
find "$HOME/Qt" -name Qt6Config.cmake
```



## Clean installation checklist

For a new Linux machine:

```bash
# 1. Install system dependencies
sudo apt update
sudo apt install \
    git \
    cmake \
    ninja-build \
    g++ \
    pkg-config \
    libgl1-mesa-dev \
    libglu1-mesa-dev \
    mesa-common-dev \
    libegl1-mesa-dev \
    libx11-dev \
    libx11-xcb-dev \
    libxcb1-dev

# 2. Install Qt using the Qt Online Installer

# 3. Clone Parkere
git clone <repository-url>
cd parkere

# 4. Make the setup script executable
chmod +x scripts/setup.sh

# 5. Configure and build
./scripts/setup.sh
```
Which should allow you to build normally with
```bash
cmake --build build/linux --parallel
```