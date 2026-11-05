# parkere
Estimate and display availability of parking spaces around Tampere (and other?)

Name comes from **Park + Tampere** and **"Park 'ere"**

## Getting started CPP
for getting the project up and running

### Requirements 
* cmake
* C++ 20 

### Build and run the math caller demo
```sh
cmake -B build
cmake --build build
build\Debug\app.exe
```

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