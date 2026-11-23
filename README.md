# parkere

Estimate and display the availability of public parking spaces around Tampere (and maybe other cities later).

The name comes from **Park + Tampere** and **"Park 'ere"**.

> **TODO:** Add a screenshot or short GIF of the map view here.

## Contents

1. [Overview](#overview)
2. [Requirements](#requirements)
3. [Installation](#installation)
4. [Building and running](#building-and-running)
5. [Tests](#tests)
6. [Python scripts](#python-scripts)
7. [Troubleshooting](#troubleshooting)
8. [Project status and TODO](#project-status-and-todo)
9. [Data sources](#data-sources)
10. [Reference implementations](#reference-implementations)
11. [License](#license)

## Overview

Parkere is a Qt 6 Qt Quick (QML) desktop application written in C++20. It shows an OpenStreetMap map of
Tampere and estimates how many public parking spaces are free in each area.

How the estimate works at the moment:

* Occupancy updates use the Tampere parking WFS, Digitraffic TMS and Nager.Date.
* Hourly profile traffic is estimated from area-attributed arrivals and departures.
* Precipitation is always zero until a weather source is integrated.
* The traffic-light API is not part of the current estimation path.

> **TODO:** Add a short architecture overview (layers, main classes, data flow from API to map).
> **TODO:** Add a short "how to read the map" section (what the colors and numbers mean).

## Requirements

Required on all platforms:

* **Git**
* **CMake 3.21 or newer** and **Ninja**
* A **C++20 compiler** that matches the Qt kit (MinGW 64-bit on Windows, GCC on Linux)
* **Qt 6.5 or newer** with these modules:
    * Qt Core, Qt Gui, Qt Qml
    * Qt Quick and Qt Quick Controls
    * Qt Location and Qt Positioning (additional libraries, needed for the map)
* **vcpkg**, cloned into the repository under `third_party/vcpkg` (see below). It builds zlib and
  OpenSSL, which the API layer needs for HTTPS requests and gzip-compressed responses. Nothing is
  installed system-wide.
* An **internet connection**: when building the first time (vcpkg downloads sources) and when running
  (map tiles are loaded from `tile.openstreetmap.org`, data from the APIs listed below)

Tested with:

| | Windows | Linux |
|---|---|---|
| Qt | 6.12.0 | 6.12.1 |
| Compiler | MinGW 13.1 64-bit | GCC (`g++`) |
| vcpkg triplet | `x64-mingw-static-release` (host: `x64-windows-release`) | `x64-linux` |
| Build directory | `build/basic-release` | `build/linux` |

> **TODO:** Add the Linux distribution(s) and GCC version that were tested (the commands below are for Ubuntu/Debian).
> **TODO:** State whether macOS is supported or planned.

### Installing Qt (all platforms)

1. Download and run the [Qt Online Installer](https://www.qt.io/download-qt-installer) (a free Qt account is needed).
2. Choose *Custom installation* and select:
    * *Qt > Qt 6.x.x > MinGW 64-bit* (Windows) or *Desktop GCC 64-bit* (Linux)
    * *Qt > Qt 6.x.x > Additional Libraries > Qt Location* and *Qt Positioning*
    * *Qt > Build Tools > MinGW 13.1.0 64-bit* (Windows only), *CMake* and *Ninja*
    * *Qt > Qt Creator* (selected by default)
3. Finish the installation. Default locations are `C:\Qt` on Windows and `~/Qt` on Linux.

If Qt is already installed but Qt Location or Qt Positioning is missing, run the Qt MaintenanceTool
(`C:\Qt\MaintenanceTool.exe` on Windows), choose *Add or remove components*, check
*Additional Libraries > Qt Location* and *Qt Positioning* and finish the update. If the project was already
configured, delete the build folder before building again.

In the commands below, replace the Qt version (`6.12.0` / `6.12.1`) and the installation folder with your own
if they differ.

## Installation

### Windows

#### 1. Install vcpkg

Third-party C++ libraries (zlib, OpenSSL) are declared in `vcpkg.json` in the repository root and built
automatically by vcpkg during the CMake configure step (manifest mode). Set vcpkg up once:

```bat
git clone https://github.com/microsoft/vcpkg third_party/vcpkg
third_party\vcpkg\bootstrap-vcpkg.bat -disableMetrics
```

The vcpkg folder and the built libraries (`vcpkg_installed/`) are ignored by git.

The first configure builds OpenSSL from source. The release-only triplet avoids building a second Debug copy
of each dependency, and later configures reuse vcpkg's binary cache.

The Qt kit uses MinGW, so vcpkg must build the libraries for MinGW too. This is done with the three options
below. **Without the triplets vcpkg builds MSVC libraries, which do not link with the MinGW kit.**

| Option | Value |
|---|---|
| `CMAKE_TOOLCHAIN_FILE` | `third_party/vcpkg/scripts/buildsystems/vcpkg.cmake` |
| `VCPKG_TARGET_TRIPLET` | `x64-mingw-static-release` |
| `VCPKG_HOST_TRIPLET` | `x64-windows-release` |

The release triplet builds only Release libraries. Its static linkage puts zlib and OpenSSL into the
executable, so no extra DLLs are needed.

> **TODO:** Add a Windows setup script (equivalent to `scripts/setup.sh` on Linux) or document that none exists.

### Linux

#### 1. Install system packages (Ubuntu/Debian)

Parkere needs a C++ build environment, `pkg-config` and the OpenGL/X11 development libraries:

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

#### 2. Install Qt

Install Qt with the Qt Online Installer (see above). Select a **Desktop GCC 64-bit** kit. A typical
installation lives in:

```bash
~/Qt/6.12.1/gcc_64/
```

The installation must contain `lib/cmake/Qt6/Qt6Config.cmake` and the module folders:

```bash
lib/cmake/Qt6Core/
lib/cmake/Qt6Gui/
lib/cmake/Qt6Qml/
lib/cmake/Qt6Quick/
lib/cmake/Qt6Location/
lib/cmake/Qt6Positioning/
```

#### 3. Run the setup script

```bash
git clone https://github.com/plmgrn/parkere
cd parkere
chmod +x scripts/setup.sh   # only needed if the script is not executable
./scripts/setup.sh
```

The script looks for Qt in the standard Qt Online Installer location. If Qt is installed somewhere else,
point it there with `QT_DIR` (where `x.x` is your installed version):

```bash
QT_DIR="/path/to/Qt/6.x.x/gcc_64" ./scripts/setup.sh
```

What `scripts/setup.sh` does:

1. Checks for the required build tools.
2. Detects the Qt installation.
3. Verifies that all required Qt modules are installed.
4. Clones `third_party/vcpkg` if it does not exist.
5. Bootstraps vcpkg if necessary.
6. Configures CMake with Ninja and the local vcpkg toolchain (triplet `x64-linux`).
7. Installs the dependencies declared in `vcpkg.json`.
8. Builds the project.

After the first successful run you do **not** need to run the script again after every change. Use the
build command in the next section instead.

### macOS

Installing in macOS works through the same installation script as linux.
The dependencies are really similiar until confirmed otherwise, so look at the earlier section for dependencies to install before blaming the setup script.

Installation from scratch:
```bash
git clone https://github.com/plmgrn/parkere
cd parkere
chmod +x scripts/setup.sh   # only needed if the script is not executable
chmod +x scripts/setup-macos.sh
./scripts/setup.sh
```

After that building should be doable with:
```bash
cmake --build build/macos --parallel
```

## Building and running

### Windows: Qt Creator (recommended)

Qt Creator finds the compiler, CMake and the Qt libraries by itself.

1. Start Qt Creator, then *File > Open File or Project...* and select `CMakeLists.txt` in the repository root.
2. Select the kit *Desktop Qt 6.x.x MinGW 64-bit*.
3. Before clicking *Configure Project*, open *Initial CMake parameters* (or, for an already configured
   project, *Projects > Build > CMake > Initial Configuration*) and add:
   ```
   -DCMAKE_TOOLCHAIN_FILE=third_party/vcpkg/scripts/buildsystems/vcpkg.cmake
   -DVCPKG_TARGET_TRIPLET=x64-mingw-static-release
   -DVCPKG_HOST_TRIPLET=x64-windows-release
   -DCMAKE_BUILD_TYPE=Release
   ```
   Select the *Release* build configuration, then click *Configure Project* (or *Re-configure with Initial Parameters*).
4. Press the green *Run* button (or Ctrl+R). The project is built and the Parkere window opens.

### Windows: command line

Open **Command Prompt (cmd)** in the repository root and run:

```bat
set QT_DIR=C:\Qt\6.12.0\mingw_64
set PATH=%QT_DIR%\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%

cmake --preset basic-release
cmake --build --preset basic-release
build\basic-release\src\parkere.exe
```

The `basic-release` preset reads Qt's location from `QT_DIR`. The two `set` lines only apply to the current
cmd window, so run them again in a new window. Configure once with `cmake --preset basic-release` and
reconfigure after changing `vcpkg.json`, the triplet or the CMake files. After changing code,
`cmake --build --preset basic-release` is enough.

### Windows: VS Code

The repository provides `.vscode/settings.json`, `.vscode/tasks.json` and the `basic-release` CMake preset.
They are configured for a Qt 6.12.0 MinGW kit and a vcpkg installation in `third_party/vcpkg`.

After installing the **CMake Tools** and **C/C++** extensions:

1. Open the repository root. CMake Tools uses `basic-release` automatically.
2. Run **CMake: Configure** once (`Ctrl+Shift+P`).
3. Run **CMake: Build** (`F7`).
4. Press `Ctrl+Shift+B` to run the default **Parkere: Build** task.
5. Run **Tasks: Run Task** and select **Parkere: Run** to build and launch the executable.

The preset sets `QT_DIR`, `PATH`, the MinGW compiler, CMake, Ninja, the Qt prefix and the vcpkg triplets, so
you do not need to set them in every VS Code terminal. They are not read from the Windows user environment
just because Qt is installed.

> **TODO:** If your Qt or MinGW paths differ, document which values in `CMakePresets.json` must be edited
> (or move machine-specific values into `CMakeUserPresets.json`).

### Windows: run without the Qt environment (double-click)

To start `parkere.exe` by double-clicking, or on a machine without Qt in `PATH`, copy the needed Qt and
compiler libraries next to the executable once after building (in the same cmd window as above):

```bat
windeployqt --qmldir src\view build\basic-release\src\parkere.exe
```

After that, `build\basic-release\src\parkere.exe` starts on its own. Run `windeployqt` again if new Qt
modules are added. zlib and OpenSSL need no deployment step, because the `x64-mingw-static-release` triplet
links them statically.

### Linux

Build after the first-time setup:

```bash
cmake --build build/linux --parallel
```

The build output goes to `build/linux/`.

> **TODO:** Add the exact command or path to start the application on Linux (probably `build/linux/src/parkere`, please verify).
> **TODO:** Document how to deploy or package the application on Linux (for example AppImage), if wanted.

## Tests

Tests are excluded from the application build by default. To enable them in an existing Windows build:

```bat
cmake --preset basic-release -DPARKERE_BUILD_TESTS=ON
cmake --build --preset basic-release
ctest --test-dir build/basic-release --output-on-failure
```

The test configure fetches GoogleTest from GitHub when it is not already available locally.

If you change the triplet or the compiler, configure a fresh build directory and remove that directory's
`vcpkg_installed` folder, because CMake caches the earlier library lookups.

> **TODO:** Add the equivalent Linux commands (`-DPARKERE_BUILD_TESTS=ON` and `ctest --test-dir build/linux ...`) once verified.
> **TODO:** Describe what the tests cover and whether they need network access.

## Python scripts

The scripts need `requests` (and `pandas` for the feasibility check):

```bash
pip install requests pandas
```

| Script | Purpose |
|---|---|
| `scripts/check_apis.py` | Live checks of the Tampere traffic-light detector metadata, traffic volumes, congestion and queue lengths. Validates the JSON structure. Live readings can be empty for some measurement types or time windows. |
| `scripts/export_tms_map.py` | Generates `tms_map.html` and `tms_stations.geojson`. The map shows current traffic-light detector amounts at their linked City of Tampere intersection locations, alongside Digitraffic TMS stations. TMS station popups also show the current five-minute rolling vehicle counts for Direction 1 and Direction 2 when available. |

Run them with `python scripts/<script>.py`.

Notes on `export_tms_map.py`: intersection markers use the published intersection coordinates, not the exact
detector locations. Devices without a matching location are reported.

> **TODO:** Add the data source feasibility check (`parking_check.py`, which writes `report.md` and `samples/`) here once its final path in the repository is decided.
> **TODO:** Add a `requirements.txt` for the Python scripts and reference it here.

## Troubleshooting

### Windows

* *Could NOT find OpenSSL* or *Could NOT find ZLIB*: vcpkg was not used. Check that `vcpkg.json` is in the
  repository root (next to the top-level `CMakeLists.txt`) and that the toolchain file option is given.
  A successful configure prints `Running vcpkg install`. Reconfigure the release preset after fixing.
* Linker errors mentioning OpenSSL/zlib symbols, or *file format not recognized*: the libraries were built
  for a different compiler. Use the `x64-mingw-static-release` target triplet and `x64-windows-release` host
  triplet, then configure a fresh build directory.
* *Could not find a package configuration file provided by "Qt6"*: `CMAKE_PREFIX_PATH` does not point to the
  Qt kit folder (the one that contains `bin` and `lib`), or Qt Location/Positioning is not installed.
* *The code execution cannot proceed because Qt6Core.dll was not found*: the Qt `bin` folder is not in
  `PATH`. Use the `set` lines above or run `windeployqt`.

### Linux

* Qt is not found: check whether Qt's CMake configuration exists, and set `QT_DIR` if needed.
  ```bash
  find "$HOME/Qt" -name Qt6Config.cmake
  ```
* `scripts/setup.sh: Permission denied`: run `chmod +x scripts/setup.sh`.

### All platforms

* The window opens but the map stays grey: check the internet connection (tiles come from `tile.openstreetmap.org`).

> **TODO:** Add the common Linux build errors you have run into (missing OpenGL/X11 headers, Qt platform plugin errors such as `xcb`).

## Project status and TODO

### Open items

- [ ] Decide on the map base and how to tie it to the rest of the app
- [ ] Check API functionality
- [ ] Ensure the API sources cite correct parking space locations (make sure the data is up-to-date)
- [ ] Decide what to use for HTTP requests (curl/libcurl is the obvious choice). Consider different
      platforms, which needs multi-target installation scripts
- [ ] Decide the license regarding usage of Qt: which Qt modules we use, what license that entails, and
      whether the licenses clash
- [ ] Integrate a weather source (precipitation is currently always zero)

### Done

- [x] Decide the UI framework (Qt Quick)
- [x] Decide how to form the estimation of available parking spaces
    - [x] How to determine a baseline availability to compare against (there are always some cars parked,
          but how many and where)
    - [x] How to determine the portion of incoming traffic that uses public parking. This needs an estimate
          of residents in the area versus visitors:
        * Vehicles departing in the mornings (workers) can be compared with returning vehicle amounts. This
          must account for weekdays, holiday season and similar variables.
        * Another option is historical data analysis. Traffic data from 2010 onwards is available at
          https://tie.digitraffic.fi/ui/tms/history/

> **TODO:** Add a short "Contributing" section (branch and commit conventions, code style, how to run the formatter and tests).
> **TODO:** Add a list of known limitations of the estimation (no street parking occupancy ground truth, 1 km population grid is coarse, and so on).

## Data sources

| Source | Used for | Link |
|---|---|---|
| Digitraffic TMS | Road traffic measurement stations (vehicle counts, speeds) | https://www.digitraffic.fi/en/road-traffic/lam/ |
| Tampere parking WFS | Parking area locations and capacities | https://data.tampere.fi/data/fi/dataset/tampereen-keskustan-maksulliset-pysakointialueet |
| Nager.Date | Public holidays | https://date.nager.at/Api |
| OpenStreetMap | Map tiles (and parking data in the Python checks) | https://www.openstreetmap.org/copyright |
| Tampere traffic-light API | Detector data, used only in the Python scripts for now | https://data.tampere.fi/data/fi/dataset/tampereen-liikennevalorajapinta |

More links:

* https://tie.digitraffic.fi/swagger/#/
* https://www.digitraffic.fi/en/api-status/
* There is a lot of other data available at [data.tampere](https://data.tampere.fi/data/fi/group/)

> **TODO:** Add the license and attribution requirements of each source (most are CC BY 4.0, OpenStreetMap is ODbL and needs the in-app attribution).
> **TODO:** Add a "Data attribution" note that matches what the application actually displays.

## Reference implementations

Other projects that use similar topics or data:

* [Parkkikartta Tampere](https://avoindata.suomi.fi/data/en_GB/showcase/arkkikarttaampere)
  ([website](https://parkkikartta.iiroaarn.io/))
    * Only shows the parking spaces
    * Broken (does not show all data)
    * Weak UI readability
* [Parkkiin](https://parkkiin.com/en/free-parking-tampere)
    * Full AI implementation (based on the UI look)
    * UI/UX in the map view is not the best
* [Parkopedia](https://fi.parkopedia.com/parking/tampere/)
    * Nicer UI and options for different views
    * Gives price data and travel estimates from the parking space to the destination
    * Shows only paid parking

## License

> **TODO:** Add a `LICENSE` file and name the license here. Per the assignment instructions the repository needs
> a clear LICENSE and README noting ownership and usage rights agreed jointly by the group members, the
> environment required to run the software, and which files are executed and for what purpose.
> The license should prevent others from simply taking and reusing the work.
> **TODO:** List the group members and the agreed ownership.
> **TODO:** Add third-party license notices (Qt, zlib, OpenSSL, GoogleTest).
