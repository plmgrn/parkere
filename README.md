# parkere

Estimate and display the availability of public parking spaces around Tampere (and maybe other cities later).

The name comes from **Park + Tampere** and **"Park 'ere"**.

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

Parkere is a Qt 6 Qt Quick (QML) desktop application written in C++20. It shows an OpenStreetMap map and
estimates how many public parking spaces are free in each area. The current prototype is wired to Helsinki.
The UI includes a city selector for Helsinki and Tampere. Switching city updates the map center,
clears the selected area, and loads the matching parking and traffic backend pipeline.

How the estimate works at the moment:

* Helsinki updates use Helsinki parking data, the HRI Helsinki traffic-count API and Nager.Date.
* Tampere updates use Tampere parking polygons, Digitraffic road traffic and Nager.Date.
* Hourly profiles combine area-attributed arrivals and departures with Nager.Date day context.
* Hourly profile traffic is estimated from area-attributed arrivals and departures.
* Precipitation is always zero until a weather source is integrated.
* The traffic-light API is not part of the current estimation path.

### Architecture

The application follows an MVC layout: QML views display the map and controls, C++ controllers
handle user actions, and models expose parking and traffic state to the UI. `main.cpp` selects the
API implementation and connects it to the controller. The controller calls `IParkereAPI`; concrete
`ParkereAPI` and data-source implementations live in `src/backend/`. Parking polygons and estimates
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
| `scripts/python_scripts/helsinki_traffic_check.py` | Smoke test and response cheat sheet for HRI Helsinki traffic metadata, Helsinki/around-Helsinki sensor catalogs and latest-hour observations. |
| `scripts/python_scripts/lidotiku_points_demo.py` | Creates an interactive OpenStreetMap of Helsinki's fixed LIDO-TIKU counters and samples their latest observations. The script uses only the Python standard library; the generated map requires internet access for Leaflet, map tiles and API refreshes. |
| `scripts/python_scripts/export_helsinki_traffic_points.py` | Exports Helsinki-area traffic measurement locations from Digitraffic, Helsinki LAM, LIDO-TIKU and the historical Helsinki CSV as an interactive map, GeoJSON and CSV. |

Run them with `python scripts/python_scripts/<script>.py`. To create the LIDO-TIKU demo map with the
default HEL LAM counters, run:

```bash
python scripts/python_scripts/lidotiku_points_demo.py
```

The output is `out/lidotiku_points_map.html`.

To export the combined Helsinki measurement-point list and map, run from the repository root:

```powershell
python -m pip install -r scripts\python_scripts\requirements-traffic-map.txt
python scripts\python_scripts\export_helsinki_traffic_points.py
```

The script needs internet access and may take a while: it retrieves LIDO-TIKU's
catalog and then makes a separate observation request for each included counter,
with four requests in parallel. It prints catalog and observation progress,
including an update about every 10 seconds while waiting. Each HTTP connection/read
uses a 60-second timeout, not a 60-second limit for the entire export. Failed
per-point observation requests produce warnings and are marked in the output.

After the script finishes, open
`out\helsinki-traffic-points\helsinki_traffic_points.html` in a browser; the same
directory contains `helsinki_traffic_points.csv` and `helsinki_traffic_points.geojson`.
The map needs internet access for
Leaflet and OpenStreetMap tiles. Search the list or toggle source layers; clicking a
list entry opens its map marker. The optional availability filter applies to both the
list and map: fresh (at most 15 minutes), recently updated (at most 2 hours), recent
history (at most 30 days), historical, ultra stale (at least 2 years) and potentially
broken (at least 10 years), plus no data reported, data of unknown age and unknown.
Years are approximated as 365.2425 days. "Potentially broken" indicates age, not a
confirmed hardware fault; historical CSV records remain historical because their
source year is not a last-update time.

Digitraffic observation periods, Helsinki LAM's latest-hour observations, and
LIDO-TIKU's latest count observations are queried during export. An empty
LAM hour or failed observation check does not prove that the point has no historical
data: such points are unknown. LIDO-TIKU's explicit absence of a stored observation
is shown as no data reported. Data reported without a usable timestamp is marked
with an asterisk rather than treated as fresh. Observation times are a snapshot from
export; the map does not fetch updates, although its age categories change with time.
To avoid overwriting files, subsequent exports require
an empty directory, e.g.:

```powershell
python scripts\python_scripts\export_helsinki_traffic_points.py --output-dir out\helsinki-traffic-points-new
```

The export uses a Helsinki-area bounding box (24.75–25.30 longitude, 60.10–60.35
latitude) for live catalogs, not the municipality boundary. LIDO-TIKU is also
filtered to Helsinki municipality 091 and excludes EcoCounter
pedestrian/cycle counters. Other LIDO-TIKU sources include historical and virtual
detectors, and its LIVA catalog does not cover every existing traffic-light loop.
Catalog records can overlap between APIs; no cross-source deduplication is attempted.
Locations do not guarantee current observations. The historical CSV is
`data\hki_liikennemaarat.csv` by default; supply `--historical-csv <path>` if needed.
Its EPSG:3879 locations are converted to WGS84 and kept separately when a station's
coordinates differ. The CSV is Helsinki Region Infoshare data under CC BY 4.0
([source](https://hri.fi/data/fi/dataset/liikennemaarat-helsingissa/resource/a652b375-548a-4ebe-a396-18500595244f)).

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




## Historical traffic prototype

The backend is wired to read `data/hki_liikennemaarat.csv` relative to the
working directory on its first historical lookup. Run the application from the
repository root to use that path. The file is not needed for live updates.
The backend calculation path connects lookup, replay and projection when
suitable sensor metadata is provided, but it is not yet connected to the map
or the UI; the application does not display historical estimates yet. The CSV
remains the persistent source; the module does not alter it or create a database.

The backend supports same-year lookups and an explicit nearest-year policy per
station and direction; ties use the earlier year. Records retain their source
year and interval. A missing direction remains empty.

The data describes a representative Monday-to-Thursday autumn traffic day,
not measurements from a particular date or an annual average. The documented
15-minute peak intervals and hourly intervals are converted from the CSV's
`autot` column to a per-hour rate. Some source totals differ from the sum of
the vehicle-class columns; the importer preserves `autot` as provided.
Coordinates remain in EPSG:3879 and direction headings are not supplied,
so these records are not yet ready for map or engine use. Direction 1 denotes
towards the city centre, except for D1-D13 where it denotes west; this is not
an exact road heading. The backend can adapt profiles when independently
resolved, source- and year-matched WGS84 positions and headings are supplied,
and can replay those inputs separately from live engine state. There is no
such heading source wired in yet. Source: City of
Helsinki / Helsinki Region Infoshare,
[Helsinki traffic data](https://hri.fi/data/fi/dataset/liikennemaarat-helsingissa/resource/a652b375-548a-4ebe-a396-18500595244f),
licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).


### Demo: synthetic traffic

The demo tests the real estimation-to-UI path with hardcoded traffic readings. It is not a
separate mock UI or a simulation of historical traffic. To enable it, build as above and run
from the repository root:

```bat
build\basic-release\src\parkere.exe --demo-traffic
```

Without `--demo-traffic`, the application uses live traffic readings. The demo still fetches
parking areas, Digitraffic station metadata, day context and map tiles from the normal sources,
so it requires an internet connection.

#### Changing traffic amounts

In [`DemoTrafficSource.cpp`](src/demo/DemoTrafficSource.cpp), edit
`kDirectionOneVehiclesPerHour` and `kDirectionTwoVehiclesPerHour`. The defaults are 1,200 and
200 vehicles/hour, respectively, for **every** loaded station. The source supplies each value
as a fresh reading for the requested five-minute bin; the engine converts the hourly rate to
the bin's vehicle count.

To give a particular station different amounts, replace the `const double rate` assignment
inside `fetchBin()` with, for example:

```cpp
double rate = sensor.direction == 1
    ? kDirectionOneVehiclesPerHour : kDirectionTwoVehiclesPerHour;
if (sensor.id == "demo-central")
    rate = sensor.direction == 1 ? 500.0 : 75.0;
```

Use the exact station ID and non-negative, finite rates in vehicles/hour. Rebuild and restart
with `--demo-traffic` after changing the code; there is no UI or file input for these values.

#### Adding points in different locations

Currently the demo creates readings for the **existing Digitraffic stations**, not arbitrary
locations. To add a synthetic station, add both directed sensor entries after
`sensors_ = *result.value();` in `DemoTrafficSource::fetchSensors()`, before `return sensors_;`:

```cpp
sensors_.push_back({"demo-central", 1, {24.94, 60.17},
                    parkere::math::common::Degrees{0.0}});
sensors_.push_back({"demo-central", 2, {24.94, 60.17},
                    parkere::math::common::Degrees{180.0}});
```

This example uses a Helsinki longitude and latitude in WGS84. Replace the ID and coordinates
for each point; IDs must not collide with real station IDs or other demo points. Headings are
degrees clockwise from north: 0 north, 90 east, 180 south and 270 west. Set the two headings to
the intended opposite travel directions. Both entries share the same ID so the UI combines their
volumes into one station. `fetchBin()` automatically supplies their rates, including any
per-station override above. Rebuild and restart after adding points. The existing catalog fetch
must still succeed and return at least one station.

Pick points within 5 km of parking-area centroids: the default attribution kernel excludes more
distant points. A finite heading and an area with positive capacity are also needed for the
reading to contribute to a displayed score. An added point does not guarantee a visible score
change: the estimator uses weighted arrivals and departures and starts with zero accumulated
demand on each launch.

Updates process the latest complete five-minute bin, at most once per bin; use Refresh after a
new bin completes. History starts empty. To inspect traffic markers, enable the traffic layer;
markers appear only when the selected hour falls inside a recorded bin, whereas occupancy may
show the latest estimate. Areas without capacity have no occupancy score.



## Project status and TODO

### Open items

- [x] Decide on the map base and add it to the app (OpenStreetMap tiles)
- [x] Check API functionality with live and test coverage
- [ ] Ensure the API sources cite correct parking space locations (make sure the data is up-to-date)
- [x] Decide what to use for HTTP requests (header-only `cpp-httplib` is used through
      `src/backend/adapters/httplib_http_client.*`)
- [x] Choose the project license (GNU Affero General Public License v3)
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
* Precipitation is always zero until a weather source is integrated.
* Traffic-light data is not guaranteed to cover all parking areas or time periods.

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
* cpp-httplib (`src/api/httplib.h`) and nlohmann/json (`src/api/json.hpp`)
* zlib and OpenSSL, installed by vcpkg for HTTP and compressed-response support
* GoogleTest, fetched only when `PARKERE_BUILD_TESTS=ON`

Review the licenses shipped by each Qt kit and dependency before redistribution. Preserve the
copyright and license notices included with vendored source files.
