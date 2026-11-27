# parkere

Parkere is a Qt Quick desktop application that displays parking-area availability estimates for Helsinki
and Tampere. Helsinki is selected by default.

## Contents

1. [Overview](#overview)
2. [Requirements](#requirements)
3. [Installation](#installation)
4. [Building and running](#building-and-running)
5. [Tests](#tests)
6. [Design document PDF](#design-document-pdf)
7. [Python scripts](#python-scripts)
8. [Troubleshooting](#troubleshooting)
9. [Project status](#project-status)
10. [Runtime data sources](#runtime-data-sources)
11. [Reference implementations](#reference-implementations)
12. [License](#license)

## Overview

Parkere is a Qt Quick (QML) desktop application written in C++20. It shows an OpenStreetMap map and an
availability score for parking areas in Helsinki and Tampere. The score is an estimate, not a counted
number of free spaces. Helsinki is selected by default. Switching city updates the map center, clears the
selected area, and loads that city's parking and traffic data.

How the estimate works at the moment:

* Helsinki estimates use Helsinki parking areas, the City of Helsinki LAM API, and Finnish public holidays.
* Tampere estimates use Tampere parking areas, Digitraffic traffic counts, and Finnish public holidays.
* The backend attributes traffic to parking areas, normalizes traffic rates, calculates estimates, and
  keeps estimate history in memory.
* The application currently supplies an empty resident baseline, so resident-profile adjustment is not
  applied.

### Architecture

The application follows an MVC layout: QML views display the map and controls, C++ controllers
handle user actions, and models expose parking and traffic state to the UI. `main.cpp` composes both
city backends. `CityParkereAPI` routes calls to the selected city's `ParkereAPI`; the Controller depends
on the shared `IParkereAPI` and `ICitySelector` contracts in `src/contract/`. `ParkingAreaListModel`
holds source data and `ParkingAreaFilterModel` provides the filtered rows used by the map and list.

For estimates, each city's parking-area and traffic sources feed the backend estimation service, which
uses the Math modules and stores results in in-memory history. Fintraffic parking-facility reports use a
separate path for facility markers and are not inputs to street-area estimates.

### How to read the map

Parking polygons use these occupancy colors:

* **Grey:** no estimate is available
* **Teal:** likely free
* **Amber:** filling up
* **Red:** likely full

The traffic overlay uses the selected city's measurement stations: Helsinki counters in Helsinki and
Digitraffic stations in Tampere. Selecting a parking polygon opens its details and availability estimate;
the sidebar list and map use the same filtered area model.

In Helsinki and Tampere, **P** markers show Fintraffic car parking facilities linked to local hubs.
Helsinki hubs are selected by city; Tampere hubs are selected by city or, if city is missing,
by the Finnish hub name "Tampere" or a name beginning with "Tampere, ". Select one to see its
facility status, capacity and, where available, reported park-and-ride spaces and observation time.
Markers use the same occupancy colors as parking areas. A recent report with usable capacity and
available-space values is classified by the facility occupancy policy; missing, stale or unusable reports
are shown as unknown. Reports older than 15 minutes or more than five minutes in the future are not
considered recent; freshness is rechecked once per minute. Facilities without a reading remain visible.
These reports are separate from the selected date and time and do not replace street-area estimates.
The map uses the center of the facility's bounding box, which may not be its entrance. Data is refreshed
with the normal update button.

## Requirements

Required on all platforms:

* **Git**
* **CMake 3.21 or newer** and **Ninja**
* A **C++20 compiler** that matches the configured Qt kit (MinGW 64-bit on Windows, GCC on Linux)
* **Qt** with these modules:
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
| Preset | `basic-release` | `linux` |
| Compiler | MinGW 64-bit | GCC (`g++`) |
| vcpkg triplet | `x64-mingw-static-release` (host: `x64-windows-release`) | `x64-linux` |
| Build directory | `build/basic-release` | `build/linux` |

Linux setup instructions target Ubuntu/Debian and check for GCC through `c++`. A macOS preset exists,
but macOS builds have not been verified or documented as officially supported.

### Installing Qt (all platforms)

1. Download and run the [Qt Online Installer](https://www.qt.io/download-qt-installer) (a free Qt account is needed).
2. Choose *Custom installation* and select:
    * A Qt MinGW 64-bit kit (Windows) or Desktop GCC 64-bit kit (Linux)
    * The *Qt Location* and *Qt Positioning* modules
    * *MinGW 64-bit* (Windows only), *CMake* and *Ninja*
    * *Qt > Qt Creator* (selected by default)
3. Finish the installation. Default locations are `C:\Qt` on Windows and `~/Qt` on Linux.

If Qt is already installed but Qt Location or Qt Positioning is missing, run the Qt MaintenanceTool
(`C:\Qt\MaintenanceTool.exe` on Windows), choose *Add or remove components*, select those modules and
finish the update. Then reconfigure with the project's preset. Remove the build directory only if
reconfiguration cannot recover from stale CMake state.

The Windows preset contains the Qt kit path and matching compiler configuration. If Qt is installed
elsewhere, update `QT_DIR` in `CMakePresets.json`; do not mix MinGW and MSVC.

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

The first configure may build OpenSSL from source if vcpkg has no suitable binary-cache package. The release-only triplet avoids building a second Debug copy of each dependency, and later configures can reuse vcpkg's binary cache.

The Qt kit uses MinGW, so vcpkg must build the libraries for MinGW too. This is done with the three options
below. **Without the triplets vcpkg builds MSVC libraries, which do not link with the MinGW kit.**

| Option | Value |
|---|---|
| `CMAKE_TOOLCHAIN_FILE` | `third_party/vcpkg/scripts/buildsystems/vcpkg.cmake` |
| `VCPKG_TARGET_TRIPLET` | `x64-mingw-static-release` |
| `VCPKG_HOST_TRIPLET` | `x64-windows-release` |

The release triplet builds only Release libraries. Its static linkage puts zlib and OpenSSL into the
executable, so no extra DLLs are needed.

There is no Windows equivalent to `scripts/setup.sh`. `scripts/setup.ps1` clones and bootstraps vcpkg
only when its executable is absent; it does not update an existing checkout or configure the project.
Then configure and build with the `basic-release` preset as described below.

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

Install Qt with the Qt Online Installer (see above). Select a **Desktop GCC 64-bit** kit and set
`QT_DIR` in the preset to that kit's path, for example:

```bash
~/Qt/<installed-kit>/gcc_64/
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
git clone https://github.com/plmgrn/parkere.git
cd parkere
chmod +x scripts/setup.sh   # only needed if the script is not executable
```

**Fresh clones may contain an empty `third_party/vcpkg` directory.** The setup script treats that
directory as an existing checkout and cannot bootstrap it. If the directory is empty, clone vcpkg
into it before running the script:

```bash
git clone https://github.com/microsoft/vcpkg.git third_party/vcpkg
```

Then run:

```bash
./scripts/setup.sh
```

If the directory is not empty but `bootstrap-vcpkg.sh` is missing, see [Linux troubleshooting](#linux-1);
do not overwrite its contents.

The script looks for Qt in the standard Qt Online Installer location. If Qt is installed somewhere else,
set `QT_DIR` to the kit directory:

```bash
QT_DIR="/path/to/Qt/<installed-kit>/gcc_64" ./scripts/setup.sh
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

## Building and running

### Windows: Qt Creator (recommended)

The repository's `basic-release` preset already selects Ninja, Release mode, and the vcpkg triplets.

1. Open the repository root's `CMakeLists.txt` in Qt Creator.
2. Select the Desktop MinGW 64-bit kit whose compiler matches the preset.
3. Select the `basic-release` configure preset and configure the project. Do not add the vcpkg or Release
   settings again; they are already in the preset.
4. Build and run the `parkere` target.

If Qt Creator does not list the preset, update Qt Creator and confirm the kit includes CMake and Ninja. If
the Qt install path differs, update `QT_DIR` in `CMakePresets.json` before configuring.

### Windows: command line

Open **Command Prompt (cmd)** in the repository root and run:

```bat
set PATH=<Qt-kit>\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%

cmake --preset basic-release
cmake --build --preset basic-release
build\basic-release\src\parkere.exe
```

The preset sets Qt's location, compiler, CMake, Ninja, and vcpkg options for configuration. Replace
`<Qt-kit>` in the `PATH` line with the kit directory configured as `QT_DIR`; this lets the executable find
Qt DLLs when run from this window. Configure once; reconfigure after changing `vcpkg.json`,
the triplet, the compiler, or CMake settings. After changing code, `cmake --build --preset basic-release`
is enough. The first configure can take several minutes while vcpkg downloads tools and installs
dependencies; it may build OpenSSL from source if no suitable binary cache is available.

### Windows: VS Code

After installing the **CMake Tools** and **C/C++** extensions, open the repository root, run **CMake:
Select Configure Preset**, choose `basic-release`, then run **CMake: Configure** and **CMake: Build**.
Use **CMake: Run Without Debugging** to launch the `parkere` target. The build task generated by VS Code's
C/C++ extension for a standalone `.cpp` file is not a project build task; use the CMake Tools commands.
If the Qt install path differs from the preset, update `QT_DIR` in `CMakePresets.json`.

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

Start the Linux build from the repository root:

```bash
./build/linux/src/parkere
```

Linux packaging is not configured in CMake; there is currently no AppImage or package target.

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

Enable and run tests for the Linux build:

```bash
cmake --preset linux -DPARKERE_BUILD_TESTS=ON
cmake --build build/linux --parallel
ctest --test-dir build/linux --output-on-failure
```

The tests cover statistics and estimation math, geodesy, traffic normalization and attribution,
Helsinki parking and traffic sources, Fintraffic facilities, backend API behavior, and UI payment
schedules and facility models. Test fixtures use in-memory sources; GoogleTest is fetched when
configuring tests, but the test cases themselves do not require live network access.

## Design document PDF

The Markdown source is `docs/design-document.md`; the generated PDF is
`generated/design-document.pdf`. To regenerate it, install Node.js 22.12 or newer and run from the
repository root:

```bash
npm --prefix tools/design-pdf ci
npm --prefix tools/design-pdf run generate
```

The installation downloads Puppeteer's Chrome for Testing, which also needs its system
libraries on Linux. Mermaid diagrams are rendered as SVG before printing. The generator
exits with an error if a diagram cannot be rendered. To convert another Markdown file or
write elsewhere, pass an input and output path after `--`:

```bash
node tools/design-pdf/generate.mjs path/to/input.md path/to/output.pdf
```

The GitHub Actions workflow regenerates and commits the PDF when the source or conversion
tool changes; it can also be started manually on a branch. It needs permission to push to
that branch.

## Python scripts

The scripts need `requests` (and `pandas` for the feasibility check):

```bash
python -m pip install -r requirements.txt
```

| Selected script | Purpose |
|---|---|
| `scripts/python_scripts/check_apis.py` | Live checks of Tampere traffic-light detector metadata, traffic volumes, congestion and queue lengths. Readings can be empty for some measurement types or time windows. |
| `scripts/python_scripts/export_tms_map.py` | Generates `scripts/tms_map/tms_map.html` and `scripts/tms_map/tms_stations.geojson`, showing Digitraffic stations and current Tampere traffic-light readings. |
| `scripts/python_scripts/helsinki_parking_check.py` | Smoke test and response cheat sheet for Helsinki parking areas and parking statistics. |
| `scripts/python_scripts/generate_helsinki_area_names.py` | Fetches Helsinki parking polygons from WFS and reverse-geocodes their centroids with the City of Helsinki Servicemap address API. It writes `src/backend/adapters/helsinki_area_names_data.cpp`; unmatched areas fall back to their feature ID. |
| `scripts/python_scripts/helsinki_traffic_check.py` | Checks the City of Helsinki LAM API, HRI dataset metadata, and Digitraffic point data. |
| `scripts/python_scripts/fintraffic_parking_check.py` | Checks Fintraffic parking-facility endpoints and representative responses. |

These are selected utilities; additional exploratory and diagnostic scripts are in `scripts/python_scripts/`.
Run a script from the repository root with `python scripts/python_scripts/<script>.py`.

For `export_tms_map.py`, intersection markers use published intersection coordinates rather than exact
detector locations. Devices without a matching location are reported.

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
* `third_party/vcpkg/bootstrap-vcpkg.sh: No such file or directory`: the repository tracks
  `third_party/vcpkg` as a Git submodule without a `.gitmodules` entry, so a fresh clone may leave
  an empty directory there. The setup script skips cloning whenever the directory exists. From the
  repository root, inspect it with `ls -la third_party/vcpkg`. If it is empty, run
  `git clone https://github.com/microsoft/vcpkg.git third_party/vcpkg` and rerun `./scripts/setup.sh`
  (with `QT_DIR` set if needed). If it is not empty, inspect or back up its contents before resolving
  the incomplete checkout; the clone command requires an empty destination.

### All platforms

* The window opens but the map stays grey: check the internet connection (tiles come from `tile.openstreetmap.org`).

* Missing OpenGL/X11 headers: install the development packages listed in the Linux setup section.
* Qt platform plugin errors mentioning `xcb`: install the X11/XCB packages in that section and
  verify that Qt is running with the matching Desktop GCC kit.

## Project status

The application supports Helsinki and Tampere. Open work is tracked in the repository's
[TODO inventory](TODO.md); this README does not duplicate its task checklist.

## Contributing

Create work on the `develop` branch or on a focused feature branch from it. Use clear commit
messages and English comments and identifiers. C++ types use PascalCase, file names follow class
names, and member variables end with an underscore. Keep changes small and add or update tests for
behavior changes.

Configure tests with `PARKERE_BUILD_TESTS=ON`, build the test targets, and run
`ctest --test-dir build/basic-release --output-on-failure` on Windows or the corresponding Linux
build directory.

## Known estimation limitations

* The estimate lacks reliable street-parking occupancy ground truth.
* The resident baseline is not wired into the application. Population or residence data is a possible
  future input, not a current model input.
* The current directional mapper does not use a road network, so it does not resolve traffic paths along
  individual streets.
* Helsinki parking capacities are area-based estimates, not live availability. The dataset mainly
  covers central Helsinki and resident-parking zones, and includes restricted car spaces such as
  accessible and taxi parking. Area details show the source's parking class, hours, duration and
  resident permit when available. Check the signs on site; unclassified areas are excluded.
* The checked-in Helsinki area-name table uses WFS-style feature IDs, matching the source lookup.
  Unmatched areas fall back to their feature ID. Payment schedules are not inferred from the Helsinki data.
* Precipitation is currently zero because no weather source is integrated.
* Facility reports and street-area estimates are separate; an available facility report is not a
  ground-truth value for a street parking area.

## Runtime data sources

| Source | Used for | Link |
|---|---|---|
| Helsinki City LAM API | Helsinki traffic measurement points and hourly vehicle counts | https://lamapi.azurewebsites.net/swagger/index.html |
| Digitraffic TMS | Tampere traffic measurement stations and vehicle counts | https://www.digitraffic.fi/en/road-traffic/lam/ |
| Tampere parking WFS | Parking area polygons and attributes; runtime WFS | https://geodata.tampere.fi/geoserver/ows |
| Tampere parking catalog | Dataset description for the runtime WFS | https://data.tampere.fi/data/fi/dataset/tampereen-keskustan-maksulliset-pysakointialueet |
| Helsinki parking WFS | Parking area polygons and estimated capacities; runtime WFS | https://kartta.hel.fi/ws/geoserver/avoindata/wfs |
| Fintraffic parking API | Parking facilities and available-space reports | https://parking.fintraffic.fi/api/v1/ |
| Nager.Date | Public holidays | https://date.nager.at/Api |
| OpenStreetMap | Map tiles | https://www.openstreetmap.org/copyright |

## Script-only data sources

The selected Python utilities also query the [Tampere traffic-light API](https://data.tampere.fi/data/fi/dataset/tampereen-liikennevalorajapinta),
the [Parkkiopas API](https://pubapi.parkkiopas.fi/public/v1/parking_area/?format=json) for checks, and the
[City of Helsinki Servicemap](https://api.hel.fi/servicemap/v2/address/) for reverse-geocoding area names.
The Helsinki traffic-check script also reads [HRI dataset metadata](https://hri.fi/data/api/action/package_show?id=helsingin-kantakaupungin-ja-asukaspysakointivyohykkeiden-pysakointipaikat);
that metadata is not a runtime traffic source. These script-only services are not inputs to the
application's current area-estimation pipeline.

Helsinki parking data: City of Helsinki, Urban Environment Division / City Survey Services,
original creator City of Helsinki, Urban Environment Division / Built Assets Management,
via Helsinki Region Infoshare, licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The data has been adapted for Parkere.

More links:

* https://tie.digitraffic.fi/swagger/#/
* https://www.digitraffic.fi/en/api-status/
* There is a lot of other data available at [data.tampere](https://data.tampere.fi/data/fi/group/)

## Data attribution

The map uses OpenStreetMap tiles. OSM requires visible attribution and a clear statement that its data
is available under the Open Database License (ODbL); tile use is also subject to the
[tile usage policy](https://operations.osmfoundation.org/policies/tiles/). `ParkingMap.qml` configures
the copyright string, and attribution is visibly rendered in the running application.
Parking estimates must not be represented as official availability guarantees.

### Provider terms

This records the public terms and metadata.

| Provider | Terms and attribution evidence |
|---|---|
| Helsinki City LAM API | The [published Swagger definition](https://lamapi.azurewebsites.net/swagger/v1/swagger.json) documents the public endpoints; it does not list a data license or reuse terms. |
| Helsinki parking WFS | The [HRI dataset metadata](https://hri.fi/data/api/action/package_show?id=helsingin-kantakaupungin-ja-asukaspysakointivyohykkeiden-pysakointipaikat) states **CC BY 4.0** and identifies the City of Helsinki as maintainer. The [WFS capabilities](https://kartta.hel.fi/ws/geoserver/avoindata/wfs?service=WFS&request=GetCapabilities) reports no fees or access constraints. |
| Tampere parking WFS | The [City of Tampere dataset page](https://data.tampere.fi/data/fi/dataset/tampereen-keskustan-maksulliset-pysakointialueet) identifies **Creative Commons Attribution 4.0** for the parking-area dataset. |
| Digitraffic TMS | The [TMS documentation](https://www.digitraffic.fi/en/road-traffic/lam/) describes the traffic data. Its [API instructions](https://www.digitraffic.fi/en/support/instructions/) describe the `Digitraffic-User` header, prohibit personal information in that header, and document request limits. The pages checked do not state a data reuse license. |
| Fintraffic Liipi parking API | The [Liipi service page](https://parking.fintraffic.fi/) identifies the service; the public API endpoint and documentation did not provide readable reuse terms during this check. |
| Nager.Date | The [Terms of Service](https://date.nager.at/legal/termsofservice) currently resolve to Nager Holidays and state that private or non-profit API use is permitted, commercial use requires active sponsorship, and holiday data may not be used to publish or operate another holiday portal. The terms page says it was last updated 2023-09-15. |
| Tampere traffic-light API (script-only) | The [City of Tampere dataset page](https://data.tampere.fi/data/fi/dataset/tampereen-liikennevalorajapinta) identifies **Creative Commons Attribution 4.0**. |
| Parkkiopas (script-only) | The [public API response](https://pubapi.parkkiopas.fi/public/v1/parking_area/?format=json) provides data but does not state reuse terms. |
| City of Helsinki Servicemap (script-only) | The [Address API documentation](https://api.hel.fi/servicemap/v2/address/) documents the endpoint but does not state a data reuse license. |

The Helsinki parking dataset is attributed to the City of Helsinki and licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), as stated in its HRI metadata.



## Reference implementations

* [Parkkikartta Tampere](https://parkkikartta.iiroaarn.io/)
* [Parkkiin](https://parkkiin.com/en/free-parking-tampere)
* [Parkopedia](https://fi.parkopedia.com/parking/tampere/)

## License

The repository is licensed under the **GNU Affero General Public License v3 (AGPL-3.0)**; the full
license text is in [`LICENSE`](LICENSE).

Third-party components include:

* Qt (Core, Gui, Qml, Quick, Location and Positioning), distributed under its applicable Qt
  license for the installed kit
* cpp-httplib (`src/third_party/httplib.h`) and nlohmann/json (`src/third_party/json.hpp`)
* zlib and OpenSSL, installed by vcpkg for HTTP and compressed-response support
* GoogleTest, fetched only when `PARKERE_BUILD_TESTS=ON`
