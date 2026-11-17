# parkere
Estimate and display availability of parking spaces around Tampere (and other?)

Name comes from **Park + Tampere** and **"Park 'ere"**

## Getting started (C++ / Qt application)
The application is a Qt 6 Qt Quick (QML) desktop app that shows an OpenStreetMap map of Tampere.
These instructions are for Windows. Tested with Qt 6.11.3, MinGW 13.1 64-bit, CMake 3.30, Ninja and vcpkg.

### Requirements
* **C++20 compiler** that matches the Qt kit (MinGW 64-bit for the `mingw_64` kit)
* **CMake 3.21 or newer** and **Ninja**
* **Git** (needed to fetch vcpkg and by vcpkg itself)
* **Qt 6.5 or newer**, with these modules:
    * **Qt Quick** and **Qt Quick Controls** (part of the base Qt installation)
    * **Qt Location** and **Qt Positioning** (additional libraries, needed for the map)
* **vcpkg** (cloned into the repository, see below). It builds zlib and OpenSSL, which the API
  layer needs for HTTPS requests and gzip-compressed responses. Nothing is installed system-wide.
* An **internet connection** when building the first time (vcpkg downloads sources) and when
  running (map tiles are loaded from `tile.openstreetmap.org`)
* Occupancy updates use the Tampere parking WFS, Digitraffic TMS and Nager.Date. The
  traffic-light API is not part of the current estimation path.
* Hourly profile traffic is estimated from area-attributed arrivals and departures.
  Precipitation remains zero until a weather source is integrated.

### Installing Qt
1. Download and run the [Qt Online Installer](https://www.qt.io/download-qt-installer) (a free Qt account is needed).
2. Choose *Custom installation* and select:
    * *Qt → Qt 6.x.x → MinGW 64-bit*
    * *Qt → Qt 6.x.x → Additional Libraries → Qt Location* and *Qt Positioning*
    * *Qt → Build Tools → MinGW 13.1.0 64-bit* (the compiler matching the kit), *CMake* and *Ninja*
    * *Qt → Qt Creator* (selected by default)
3. Finish the installation. The default location is `C:\Qt`.

If Qt is already installed but Qt Location or Qt Positioning is missing, run
`C:\Qt\MaintenanceTool.exe` → *Add or remove components* → *Qt → Qt 6.x.x → Additional Libraries*,
check **Qt Location** and **Qt Positioning** and finish the update. If the project was already configured,
delete the `build` folder before building again.

In the commands below, replace `6.11.3` with your Qt version and `C:\Qt` with your installation folder
if they differ.

### Installing third-party libraries (vcpkg)
Third-party C++ libraries (zlib, OpenSSL) are declared in `vcpkg.json` in the repository root and
built automatically by vcpkg during the CMake configure step (manifest mode). Set vcpkg up once:
```bat
git clone https://github.com/microsoft/vcpkg third_party/vcpkg
third_party\vcpkg\bootstrap-vcpkg.bat -disableMetrics
```
The vcpkg folder and the built libraries (`vcpkg_installed/`) are ignored by git.

The first configure builds OpenSSL from source. The release-only triplet below avoids
building a second Debug copy of each dependency; later configures reuse vcpkg's binary cache.

The Qt kit uses MinGW, so vcpkg must build the libraries for MinGW too. This is done with the
three `-D` options below (toolchain file and triplets). **Without the triplets vcpkg builds MSVC
libraries, which do not link with the MinGW kit.**

| Option | Value |
|---|---|
| `CMAKE_TOOLCHAIN_FILE` | `third_party/vcpkg/scripts/buildsystems/vcpkg.cmake` |
| `VCPKG_TARGET_TRIPLET` | `x64-mingw-static-release` |
| `VCPKG_HOST_TRIPLET` | `x64-windows-release` |

The release triplet builds only Release libraries. Its static linkage puts zlib and OpenSSL
into the executable, so no extra DLLs are needed.

### Recommended: build and run with Qt Creator
This is the easiest way, because Qt Creator finds the compiler, CMake and the Qt libraries by itself.
1. Start Qt Creator → *File* → *Open File or Project…* → select `CMakeLists.txt` in the repository root.
2. Select the kit *Desktop Qt 6.x.x MinGW 64-bit*.
3. Before clicking *Configure Project*, open *Initial CMake parameters* (or, for an already configured
   project, *Projects* → *Build* → *CMake* → *Initial Configuration*) and add:
   ```
   -DCMAKE_TOOLCHAIN_FILE=third_party/vcpkg/scripts/buildsystems/vcpkg.cmake
   -DVCPKG_TARGET_TRIPLET=x64-mingw-static-release
   -DVCPKG_HOST_TRIPLET=x64-windows-release
   -DCMAKE_BUILD_TYPE=Release
   ```
   Select the *Release* build configuration, then click *Configure Project* (or *Re-configure with Initial Parameters*).
4. Press the green *Run* button (or Ctrl+R). The project is built and the Parkere window opens.

### Build and run from the command line
Open **Command Prompt (cmd)** in the repository root and run:
```bat
set QT_DIR=C:\Qt\6.11.3\mingw_64
set PATH=%QT_DIR%\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%

cmake --preset basic-release
cmake --build --preset basic-release
build\basic-release\src\parkere.exe
```
The `basic-release` preset reads Qt's location from `QT_DIR`. The two `set` lines only apply to the current
cmd window, so run them again in a new window. Configure once with `cmake --preset basic-release`
and reconfigure after changing `vcpkg.json`, the triplet, or CMake files. After changing code,
`cmake --build --preset basic-release` is enough.

In VS Code's CMake Tools, select the `basic-release` configure preset before building so the Ninja/MinGW
configuration is used.

### Build and run tests
Tests are excluded from the application build by default. To enable them in an existing build:
```bat
cmake --preset basic-release -DPARKERE_BUILD_TESTS=ON
cmake --build --preset basic-release
ctest --test-dir build/basic-release --output-on-failure
```
The test configure fetches GoogleTest from GitHub when it is not already available locally.

If you change the triplet or the compiler, configure a fresh build directory and remove that
directory's `vcpkg_installed` folder, because CMake caches the earlier library lookups.

### Run without the Qt environment (double-click)
To start `parkere.exe` by double-clicking or on a machine without Qt in `PATH`, copy the needed Qt
and compiler libraries next to the executable once after building (in the same cmd window as above):
```bat
windeployqt --qmldir src\view build\basic-release\src\parkere.exe
```
After that, `build\basic-release\src\parkere.exe` starts on its own. Run `windeployqt` again if new Qt modules are added.
zlib and OpenSSL need no deployment step, because the `x64-mingw-static-release` triplet links them statically.

### Troubleshooting
* *Could NOT find OpenSSL* or *Could NOT find ZLIB*: vcpkg was not used. Check that `vcpkg.json` is in the
  repository root (next to the top-level `CMakeLists.txt`) and that the toolchain file option is given.
  A successful configure prints `Running vcpkg install`. Reconfigure the release preset after fixing.
* Linker errors mentioning OpenSSL/zlib symbols, or *file format not recognized*: the libraries were built
  for a different compiler. Use the `x64-mingw-static-release` target triplet and `x64-windows-release` host triplet,
  then configure a fresh build directory.
* *Could not find a package configuration file provided by "Qt6"*: `CMAKE_PREFIX_PATH` does not point
  to the Qt kit folder (the one that contains `bin` and `lib`), or Qt Location/Positioning is not installed.
* *The code execution cannot proceed because Qt6Core.dll was not found*: the Qt `bin` folder is not in
  `PATH`. Use the `set` lines above or run `windeployqt`.
* The window opens but the map stays grey: check the internet connection.

The `app` target is a small example of how a TBI-facing caller can use the math
library through the `parkere_math.hpp` umbrella header. It creates parking
polygons, directed sensors, a baseline profile and the estimation engine once;
then it submits fixed five-minute observations and
passes the returned polygon state into the next step. The fixture uses synthetic
geometry, rates and a zero-valued baseline, so its estimates are illustrative,
not live parking predictions. A real caller should replace these inputs with
its map/configuration, calibrated baseline and quality-tagged detector readings.
Call `EstimationEngine::step` after each complete, non-overlapping input window;
the caller supplies the bin timestamp/length, day type and raw observations, and
keeps timestamps in the same clock basis as its baseline profiles and daily reset.

### Math UML diagrams and API docs

The optional math documentation uses:

* `clang-uml` to generate a class relationship diagram and a call sequence diagram.
* Doxygen with Graphviz (`dot`) to generate browsable API docs and function call graphs.
* PlantUML is optional and renders the generated sequence/class `.puml` files as SVG.

Install the tools you want to use, then configure with a generator that exports a
`compile_commands.json` file (Ninja is supported by CMake):

```sh
cmake -S . -B build-ninja-msvc -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

Generate the diagrams and/or API documentation with:

```sh
cmake --build build-ninja-msvc --target math_uml
cmake --build build-ninja-msvc --target math_uml_mermaid
cmake --build build-ninja-msvc --target math_uml_verbose
cmake --build build-ninja-msvc --target math_api_docs
```

If PlantUML is installed, also run
`cmake --build build-ninja-msvc --target render_math_uml` to create SVGs.


## Python API check
* needs requests (can use pip for installing)
    ```pip install requests```
* run script:
    ```python scripts/check_apis.py```
* includes live checks for Tampere traffic-light detector metadata, traffic volumes,
  congestion, and queue lengths. These checks validate JSON structure; live readings
  can be empty for some measurement types or time windows.

## Traffic map export
Run `python scripts/export_tms_map.py` to generate `tms_map.html` and
`tms_stations.geojson`. The map includes current traffic-light detector amounts at
their linked City of Tampere intersection locations, alongside Digitraffic TMS
stations. TMS station popups also show current five-minute rolling vehicle-count
readings for Direction 1 and Direction 2 when available. Intersection markers use the
published intersection coordinates rather than exact detector locations; devices
without a matching location are reported.

## TODO
- [ ] Need to decide on what map base to use
    - [ ] And how to tie it with rest of the app
- [ ] Check API functionality
- [x] Think about how to form the estimation of available parking spaces
    - [ ] Ensure the API sources cite correct parking space locations
        * (make sure the data is up-to-date)
    - [x] How to determine a baseline availability to compare/calculate against
        * E.g. there are always some cars parked, but how many and where
    - [x] How to determine the portion of incoming traffic that will use public parking
        * Need to estimate the amount of residents in the area vs visitors
            * Could use traffic data on vehicles departing in the mornings (workers) with returning vehicle amounts
                * This needs to take account of variables like weekdays/holiday season/etc.
            * Another possibility is historical data analysis
                * Traffic data from 2010 ->, available @ https://tie.digitraffic.fi/ui/tms/history/
- [x] Decide the UI framework
- [ ] Figure out what should be used for HTTP requests
    * curl/libcurl is the first obvious choice
    * Possibility of different platforms? -> Needs multitarget installation scripts
- [x] License of the software
    * as per assignment instructions:
        ```
        The repositories should have clear LICENCE and README files, noting ownership and usage
        rights agreed jointly by group members, as well as the environment required to run the software,
        and what files need to be executed and for which purpose. 
        ```
    * We need a license that prevents any1 stealing this grand piece of technology, which was achieved with hard work
- [ ] License regarding usage of Qt
    * What Qt do we use and what license does that entail
    * Do the licenses clash?



### API Data sources
* https://www.digitraffic.fi/en/road-traffic/lam/
* https://tie.digitraffic.fi/swagger/#/
* https://www.digitraffic.fi/en/api-status/
* https://data.tampere.fi/data/fi/dataset/tampereen-liikennevalorajapinta
* https://data.tampere.fi/data/fi/dataset/tampereen-keskustan-maksulliset-pysakointialueet
    * There is also bunch of other data available at [data.tampere](https://data.tampere.fi/data/fi/group/)


### Other reference implementations on similiar topic / data
* [Parkkikartta Tampere](https://avoindata.suomi.fi/data/en_GB/showcase/arkkikarttaampere)
    * [The actual website](https://parkkikartta.iiroaarn.io/)
    * **NOTES**
        * Only shows the parking spaces
        * Broken (Doesn't show all data)
        * UI readability weak
* [Parkkiin](https://parkkiin.com/en/free-parking-tampere)
    * **NOTES**
        * Full AI implementation (based on UI look)
        * UI/UX in the map view isn't the best
* [Parkopedia](https://fi.parkopedia.com/parking/tampere/)
    * **NOTES**
        * Nicer UI
        * Options for different views
        * Gives price data
        * Gives travel estimates from parking space to destination
        * Shows only paid parking :DD
