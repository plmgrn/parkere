# parkere

Estimate and display the availability of public parking spaces around Tampere (and maybe other cities later).

The name comes from **Park + Tampere** and **"Park 'ere"**.

## Contents

1. [Overview](#overview)
2. [Requirements](#requirements)
3. [Installation](#installation)
4. [Building and running](#building-and-running)
5. [Tests](#tests)
6. [Design document PDF](#design-document-pdf)
7. [Python scripts](#python-scripts)
8. [Troubleshooting](#troubleshooting)
9. [Project status and TODO](#project-status-and-todo)
10. [Data sources](#data-sources)
11. [Reference implementations](#reference-implementations)
12. [License](#license)

## Overview

Parkere is a Qt 6 Qt Quick (QML) desktop application written in C++20. It shows an OpenStreetMap map and
estimates how many public parking spaces are free in each area. The current prototype is wired to Helsinki.
The UI includes a city selector for Helsinki and Tampere. Switching city updates the map center,
clears the selected area, and loads the matching parking and traffic backend pipeline.

How the estimate works at the moment:

* Helsinki updates use Helsinki parking data, the HRI Helsinki traffic-count API and Nager.Date.
* Tampere updates use Tampere parking polygons, Digitraffic road traffic and Nager.Date.
* Hourly profile traffic is estimated from area-attributed arrivals and departures.
* Precipitation is always zero until a weather source is integrated.
* The traffic-light API is not part of the current estimation path.

### Architecture

The application follows an MVC layout: QML views display the map and controls, C++ controllers
handle user actions, and models expose parking and traffic state to the UI. `main.cpp` selects the
API implementation and connects it to the controller. The controller calls `IParkereAPI`, defined
with `ICitySelector` and Qt-free DTOs in `src/contract/`; concrete `ParkereAPI` and data-source
implementations live in `src/backend/`. Parking polygons and estimates
are loaded into `ParkingAreaListModel`, while map selection and details are managed by
`SelectionModel`.

Data flows from the backend HTTP adapters for Tampere and Digitraffic through the estimation
engine, into `IParkereAPI`, and from `MapController` to the Qt models and QML views.

### How to read the map

Parking polygons use these occupancy colors:

* **Grey:** no estimate is available
* **Teal:** likely free
* **Amber:** filling up
* **Red:** likely full

The traffic overlay shows Digitraffic measurement stations when enabled. Selecting a parking
polygon opens its details and occupancy estimate; the sidebar list and map use the same area model.

In Helsinki and Tampere, **P** markers show Fintraffic car parking facilities linked to local hubs.
Helsinki hubs are selected by city; Tampere hubs are selected by city or, if city is missing,
by the Finnish hub name "Tampere" or a name beginning with "Tampere, ". Select one to see its
facility status, capacity and, where available, reported park-and-ride spaces and observation time.
Blue markers have a recent report with positive
reported capacity; outlined markers do not. Readings older than 15 minutes (or more than five
minutes in the future) are marked outdated or invalid; freshness is rechecked once per minute.
Facilities without a reading remain visible.
These reports are separate from the selected date and time and do not replace street-area estimates.
The map uses the center of the facility's bounding box, which may not be its entrance.
Data is refreshed with the normal update button. Provider license and attribution terms must be
verified before release.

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

Linux build instructions currently target Ubuntu/Debian and the setup script checks for GCC
through `c++`; the team has not yet recorded a specific distribution and GCC version for formal
support. macOS has a preset in `CMakePresets.json`, but macOS builds are not yet verified or
documented as officially supported.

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

The Windows preset uses `C:/Qt/6.12.0/mingw_64` by default. If Qt is installed elsewhere, change the
`QT_DIR` value once in `CMakePresets.json`. Keep the MinGW compiler in the preset matched to the Qt kit;
do not mix MinGW and MSVC.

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

There is no Windows equivalent to `scripts/setup.sh`. Use `scripts/setup.ps1` to install or update
vcpkg, then configure and build with the `basic-release` preset as described below.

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
git clone https://github.com/plmgrn/parkere.git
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

## Building and running

### Windows: Qt Creator (recommended)

The repository's `basic-release` preset already selects Ninja, Release mode, and the vcpkg triplets.

1. Open the repository root's `CMakeLists.txt` in Qt Creator.
2. Select the kit *Desktop Qt 6.12.0 MinGW 64-bit*. Its compiler must be MinGW 13.1, matching the preset.
3. Select the `basic-release` configure preset and configure the project. Do not add the vcpkg or Release
   settings again; they are already in the preset.
4. Build and run the `parkere` target.

If Qt Creator does not list the preset, update Qt Creator and confirm the kit includes CMake and Ninja. If
the Qt install path differs, update `QT_DIR` in `CMakePresets.json` before configuring.

### Windows: command line

Open **Command Prompt (cmd)** in the repository root and run:

```bat
set PATH=C:\Qt\6.12.0\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%

cmake --preset basic-release
cmake --build --preset basic-release
build\basic-release\src\parkere.exe
```

The preset sets Qt's location, compiler, CMake, Ninja, and vcpkg options for configuration. The `PATH` line
lets the executable find Qt DLLs when run from this window. If you change `QT_DIR` in the preset, update
the corresponding Qt `bin` path in this line too. Configure once; reconfigure after changing `vcpkg.json`,
the triplet, the compiler, or CMake settings. After changing code, `cmake --build --preset basic-release`
is enough. The first configure can take several minutes while vcpkg downloads tools and builds OpenSSL;
subsequent configures reuse the installed dependencies.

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
cmake -S . -B build/linux -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/third_party/vcpkg/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET=x64-linux \
    -DPARKERE_BUILD_TESTS=ON
cmake --build build/linux --parallel
ctest --test-dir build/linux --output-on-failure
```

The tests cover statistics and estimation math, geodesy, traffic normalization, attribution,
backend API behavior, and UI parking-payment schedules. Test fixtures use in-memory sources;
GoogleTest is fetched when configuring tests, but the test cases themselves do not require live
network access.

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

| Script | Purpose |
|---|---|
| `scripts/check_apis.py` | Live checks of the Tampere traffic-light detector metadata, traffic volumes, congestion and queue lengths. Validates the JSON structure. Live readings can be empty for some measurement types or time windows. |
| `scripts/export_tms_map.py` | Generates `tms_map.html` and `tms_stations.geojson`. The map shows current traffic-light detector amounts at their linked City of Tampere intersection locations, alongside Digitraffic TMS stations. TMS station popups also show the current five-minute rolling vehicle counts for Direction 1 and Direction 2 when available. |
| `scripts/python_scripts/helsinki_parking_check.py` | Smoke test and response cheat sheet for Helsinki parking areas and parking statistics. |
| `scripts/python_scripts/generate_helsinki_area_names.py` | Generates street-address display names for Helsinki parking areas (the Parkkiopas API has none) by reverse-geocoding each area's centroid with the Helsinki Servicemap address API. Areas sharing an address are numbered, e.g. "Kaartinkuja 3 (2)". Writes `src/backend/adapters/helsinki_area_names_data.cpp`, which is committed and compiled into the app. Re-run it when Parkkiopas adds new areas; takes about ten minutes. Areas missing from the table are shown as "Parking area" plus the start of their id. |
| `scripts/python_scripts/helsinki_traffic_check.py` | Smoke test and response cheat sheet for HRI Helsinki traffic metadata, Helsinki/around-Helsinki sensor catalogs and latest-hour observations. |

Run them with `python scripts/python_scripts/<script>.py`.

Notes on `export_tms_map.py`: intersection markers use the published intersection coordinates, not the exact
detector locations. Devices without a matching location are reported.

There is no `parking_check.py` or generated `report.md`/`samples/` tree in the repository yet.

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

* Missing OpenGL/X11 headers: install the development packages listed in the Linux setup section.
* Qt platform plugin errors mentioning `xcb`: install the X11/XCB packages in that section and
  verify that Qt is running with the matching Desktop GCC kit.

## Project status and TODO

### Open items

- [ ] Find an API source for the **parking**-parking spaces
  - Meaning areas marked P in the **map** are not retrieved from API as they might be privately owned
- [ ] Ensure the API sources cite correct parking space locations (make sure the data is up-to-date)
- [ ] Integrate a weather source (precipitation is currently always zero)

### Done

- [x] Decide on the map base and add it to the app (OpenStreetMap tiles)
- [x] Check API functionality with live and test coverage
- [x] Decide what to use for HTTP requests (header-only `cpp-httplib` is used through
      `src/backend/adapters/httplib_http_client.*`)
- [x] Choose the project license (GNU Affero General Public License v3)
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
* Public population or residence data may be coarse and does not describe every visitor.
* The current model does not map traffic flows to individual streets.
* Helsinki parking capacities are area-based estimates, not live availability. The dataset mainly
  covers central Helsinki and resident-parking zones, and includes restricted car spaces such as
  accessible and taxi parking. Area details show the source's parking class, hours, duration and
  resident permit when available. Check the signs on site; unclassified areas are excluded.
* Helsinki parking IDs changed with the WFS source; estimates associated with old IDs do not apply
  to the new areas. Payment schedules are not inferred from the Helsinki data.
* Precipitation is always zero until a weather source is integrated.
* Traffic-light data is not guaranteed to cover all parking areas or time periods.

## Data sources

| Source | Used for | Link |
|---|---|---|
| Digitraffic TMS | Road traffic measurement stations (vehicle counts, speeds) | https://www.digitraffic.fi/en/road-traffic/lam/ |
| Tampere parking WFS | Parking area locations and capacities | https://data.tampere.fi/data/fi/dataset/tampereen-keskustan-maksulliset-pysakointialueet |
| Helsinki parking WFS | Parking area locations and estimated capacities | https://hri.fi/data/fi/dataset/helsingin-kantakaupungin-ja-asukaspysakointivyohykkeiden-pysakointipaikat |
| Nager.Date | Public holidays | https://date.nager.at/Api |
| OpenStreetMap | Map tiles (and parking data in the Python checks) | https://www.openstreetmap.org/copyright |
| Tampere traffic-light API | Detector data, used only in the Python scripts for now | https://data.tampere.fi/data/fi/dataset/tampereen-liikennevalorajapinta |

Helsinki parking data: City of Helsinki, Urban Environment Division / City Survey Services,
original creator City of Helsinki, Urban Environment Division / Built Assets Management,
via Helsinki Region Infoshare, licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The data has been adapted for Parkere.

More links:

* https://tie.digitraffic.fi/swagger/#/
* https://www.digitraffic.fi/en/api-status/
* There is a lot of other data available at [data.tampere](https://data.tampere.fi/data/fi/group/)

## Data attribution

The application displays an OpenStreetMap basemap. The map plugin includes the attribution
`© OpenStreetMap contributors`, as required for OSM tiles. Street-map data and parking estimates
must not be represented as official availability guarantees.

Before a release, verify and record the license/attribution terms for each live data provider
(Digitraffic, Tampere WFS, Nager.Date and the Tampere traffic-light API) against the provider's
current terms.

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

The repository is licensed under the **GNU Affero General Public License v3 (AGPL-3.0)**; the full
license text is in [`LICENSE`](LICENSE). Repository ownership and the names of all contributors
should be agreed on and documented jointly by the group.

Third-party components include:

* Qt 6 (Core, Gui, Qml, Quick, Location and Positioning), distributed under its applicable Qt
  license for the installed kit
* cpp-httplib (`src/third_party/httplib.h`) and nlohmann/json (`src/third_party/json.hpp`)
* zlib and OpenSSL, installed by vcpkg for HTTP and compressed-response support
* GoogleTest, fetched only when `PARKERE_BUILD_TESTS=ON`

Review the licenses shipped by each Qt kit and dependency before redistribution. Preserve the
copyright and license notices included with vendored source files.
