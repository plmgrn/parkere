# parkere
Estimate and display availability of parking spaces around Tampere (and other?)

Name comes from **Park + Tampere** and **"Park 'ere"**

## Getting started (C++ / Qt application)
The application is a Qt 6 Qt Quick (QML) desktop app. These instructions are for Windows.

### Requirements
* Qt 6.5 or newer, installed with the [Qt Online Installer](https://www.qt.io/download-qt-installer).
  Select:
    * a Qt 6.x kit: **MinGW 64-bit** (or **MSVC 2022 64-bit** if Visual Studio 2022 is installed)
    * the matching compiler under *Build Tools* (e.g. *MinGW 13.1.0 64-bit*) when using MinGW
    * *CMake* and *Ninja* under *Build Tools* (or install them separately)
* Qt modules used: **Qt Quick** and **Qt Quick Controls** (both part of the base Qt installation)
* CMake 3.21 or newer
* A C++17 compiler (use the same compiler the Qt kit was built with)

In the commands below, replace the paths with your own Qt installation,
e.g. `C:/Qt/6.8.3/mingw_64` and `C:/Qt/Tools/mingw1310_64`.

### Build from the command line (MinGW + Ninja)
Open a terminal (cmd) in the repository root:
```bat
set PATH=C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;%PATH%
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64
cmake --build build
```

With the MSVC kit, run the same commands in the *x64 Native Tools Command Prompt for VS 2022*,
use `-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64` and leave out `-G Ninja`
(the executable then ends up in `build\src\Debug\`).

### Run
The Qt DLLs must be found when the program starts. Either add the Qt kit's `bin` folder to `PATH`:
```bat
set PATH=C:\Qt\6.8.3\mingw_64\bin;%PATH%
build\src\parkere.exe
```
or copy the needed Qt libraries next to the executable once with `windeployqt`:
```bat
C:\Qt\6.8.3\mingw_64\bin\windeployqt.exe --qmldir src\view build\src\parkere.exe
build\src\parkere.exe
```

### Alternative: Qt Creator
1. Open Qt Creator → *File* → *Open File or Project…* → select `CMakeLists.txt` in the repository root.
2. Choose a Qt 6.5+ kit and click *Configure Project*.
3. Build and run with the green *Run* button (Ctrl+R). Qt Creator sets up the paths automatically.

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
- [ ] Think about how to form the estimation of available parking spaces
    - [ ] Ensure the API sources cite correct parking space locations
        * (make sure the data is up-to-date)
    - [ ] How to determine a baseline availability to compare/calculate against
        * E.g. there are always some cars parked, but how many and where
    - [ ] How to determine the portion of incoming traffic that will use public parking
        * Need to estimate the amount of residents in the area vs visitors
            * Could use traffic data on vehicles departing in the mornings (workers) with returning vehicle amounts
                * This needs to take account of variables like weekdays/holiday season/etc.
            * Another possibility is historical data analysis
                * Traffic data from 2010 ->, available @ https://tie.digitraffic.fi/ui/tms/history/
- [ ] Decide the UI framework
- [ ] Figure out what should be used for HTTP requests
    * curl/libcurl is the first obvious choice
    * Possibility of different platforms? -> Needs multitarget installation scripts
- [ ] License of the software
    * as per assignment instructions:
        ```
        The repositories should have clear LICENCE and README files, noting ownership and usage
        rights agreed jointly by group members, as well as the environment required to run the software,
        and what files need to be executed and for which purpose. 
        ```
    * We need a license that prevents any1 stealing this grand piece of technology, which was achieved with hard work



### Possible API Data sources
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