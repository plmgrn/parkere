# Parkere – Design Document

COMP.SE.110 Software Design, 2026

Group: TAOP

Members: Pietari Vähäkuopus, Otto Palmgren, Tatu Paukkeri, Atte Toivanen

Version: Final 27.11.2026

---

### Table of Contents

|ID|Topic|
|---|---|
|1|Overview|
|2|Prototype|
|3|Use case and data sources|
|4|Technologies|
|5|Architecture|
|6|Division of labour|
|7|Use of AI tools|
|8|Self-evaluation|

## 1. Overview

Parkere is a map-based desktop application that helps a driver decide where to park in Helsinki or Tampere. It shows the city's parking areas on a map. For each area, the user can see whether it is paid or parking disc parking, the paid hours, the maximum parking time and whether a permit is needed. The map also shows parking facilities and their free spaces from Fintraffic.

The application also gives each area an occupancy estimate: "LIKELY FREE", "FILLING UP" or "LIKELY FULL". No open real-time occupancy data exist for most street parking, so the estimate is calculated by combining the parking area data with traffic volumes from Digitraffic (Tampere) and the City of Helsinki's traffic counters (Helsinki). Because of the limited time, the estimate is not fully reliable, so it is a smaller part of the application.

### 1.1 Existing solutions

| Service | What it does | Gap we address |
|---|---|---|
| Parkkikartta Tampere | Shows parking areas on a map | No occupancy information, incomplete data, weak readability |
| Parkkiin | Lists free parking in Tampere | Map view UI/UX is weak, no occupancy information |
| Parkopedia | Prices, several views, travel time to destination | Covers paid parking facilities only, no estimate based on traffic or weather |

## 2. Prototype



**Link:** [Figma link](https://www.figma.com/make/QgyllOAFfrif0U4BvwwykR/Parkere-prototype?fullscreen=1&code-node-id=0-6)

### 2.1 Views

| Main view | Flashcard |
|:---:|:---:|
| <img src="../media/screenshots/main_view.png" width="350"> | <img src="../media/screenshots/flashcard.png" width="350"> |
| **List of the parking spots** | **Toggles** |
| <img src="../media/screenshots/list_of_parks.png" width="350"> | <img src="../media/screenshots/toggles.png" width="350"> |

<!-- Briefly describe each view and how the user moves between them. -->

### 2.2 How the prototype covers the requirements

| Requirement | How it is shown in the prototype |
|---|---|
| Data from multiple APIs | Parking, traffic and weather data are all visualized in the prototype. |
| Data combined meaningfully | Parking and traffic data points are demonstrated on a map. Each parking area has an occupancy estimate which is calculated by combining the parking area data with traffic volumes. |
| Visualizations (graphs, maps, …) | Data points on a map, each parking area has a "detail panel", color coding. |
| User can adjust parameters (date, location, …) | User can filter parking areas by name, parking zones and paid/disc. Date and time can be adjusted. |
| User can select which data is shown | Traffic data layer can be enabled/disabled. |

### 2.3 API test prototype

Demonstrates the fetched traffic measurement points on a map, along with data of the traffic.

Gives an overview of available traffic data to base our approach on the project off of.

![Map_with_datapoints](../media/screenshots/demo_script_map.png)

Note that this is not a view that will be in the final product, as this shows traffic measurement points.

## 3. Use case and data sources

### 3.1 Use case

1. The user opens the application. The map shows the parking areas of Helsinki. The user can switch the city to Tampere.
2. The user clicks a parking area. The detail panel shows whether the area is paid or parking disc parking, the paid hours, the maximum parking time and whether a permit is needed. The panel also shows the occupancy estimate.
3. The user filters the map, for example to show only parking disc areas or areas in a certain payment zone, and picks a parking area.
4. The user switches to parking facilities and sees how many free spaces they have.
5. The user turns on the traffic layer to see the measurement stations and their traffic volumes.

### 3.2 Data sources

| Data source | Data used | Format | Authentication | Notes |
|---|---|---|---|---|
| Tampere parking areas (City of Tampere, GeoServer WFS) | Parking area polygons and attributes | GeoJSON via WFS | None | Static data, last updated 2019. Requested in WGS84 (EPSG:4326). License CC BY 4.0 |
| Helsinki parking areas (City of Helsinki, kartta.hel.fi WFS) | Parking area polygons and attributes | GeoJSON via WFS | None | Requested in WGS84, in pages of 1000 features |
| Digitraffic TMS (Fintraffic) | Tampere: sensor stations, directions and 5-minute vehicle counts | JSON | None (`Digitraffic-User` header sent) | Real-time data |
| Helsinki traffic counters (HRI LAM API) | Helsinki: counting points, directions and hourly vehicle counts | JSON | None | Latest hours only |
| Fintraffic parking API | Parking facilities: location, capacity, free spaces | JSON | None | Both cities |
| Nager.Date | Public holidays in Finland | JSON | None | Used to pick the day type (weekday, Saturday, Sunday or holiday) |

The midterm plan also had FMI weather data and the Tampere traffic-light API. They are not used. The traffic-light API returned no measurement data, and there was not enough time to add the weather data.

### 3.3 Combining the data

The data is combined by location and time.

**Location.** Each traffic sensor has a position and a driving direction. A vehicle heading towards a parking area is a possible arrival, and a vehicle heading away from it is a possible departure. The weight of a sensor for an area is larger when the area is close to the sensor, lies in the driving direction and has a large capacity. Each area gets traffic from several sensors, not only the nearest one.

**Time.** Traffic is handled in 5-minute time bins. For each bin, the backend sums the weighted arrivals and departures of each area. The running total is reduced by a typical resident profile that depends on the day type and time of day.

**Score.** The result is the estimated number of parked cars. The score is this number as a share of the area's capacity (0–100). The score is turned into a level: likely free, filling up or likely full. An area without a known capacity gets no score.

The details of the calculation are in `docs/parkere-math-design.md`.


### 3.4 API testing

The APIs the project might use have been tested methodically with scripts checking status and data the APIs return.
For traffic estimates the data has been eye-checked to seem valid, along with placing the datapoints on a map, providing an overview for further ideation on the parking estimation and areas.

The script checks HTTP status and response type, parses JSON, and validates key fields and geometry. It reports compact counts and field coverage, plus response time and size. `WARN` means the endpoint responded but has null measurement values or no current measurements; it is not a request failure. Numeric ranges are observed values, not judgments of accuracy or acceptable limits.

| API / service tested | Data validation summary | Time | Type | Size | Status | Verdict |
|---|---|---:|---|---:|---| --- |
| TMS stations | 521; valid IDs and coordinates 521/521 | 172 ms | JSON | 209.8 kB | PASS | Good |
| TMS sensors | 103; IDs/names 103/103; units 96/103 | 177 ms | JSON | 50.3 kB | PASS | Good |
| TMS sensor constants | 510 stations; numeric constants 3,708/3,708 | 160 ms | JSON | 463.3 kB | PASS | Good |
| TMS data for station 23101 | 24 sensor values; numeric/timestamp coverage 24/24 | 160 ms | JSON | 6.7 kB | PASS | Good |
| Digitraffic Swagger UI | Page returned | 37 ms | HTML | 3.3 kB | PASS | Good |
| Digitraffic status page | Page returned | 28 ms | HTML | 92.5 kB | PASS | Good |
| Digitraffic API status docs | Page returned | 27 ms | HTML | 41.5 kB | PASS | Good |
| Tampere traffic-light detector metadata | 1,531 detectors / 169 devices; unique IDs 1,531/1,531 | 67 ms | JSON | 59.1 kB | PASS | Good |
| Tampere traffic-light volumes | 1,262; metadata/timestamps 1,262/1,262; numeric values 1,246/1,262 | 66 ms | JSON | 172.2 kB | WARN | Some measurement points might not give full data |
| Tampere traffic-light congestion | 920; metadata/timestamps 920/920; numeric values 1,814/1,840 | 63 ms | JSON | 142.0 kB | WARN | Some measurement points might not give full data |
| Tampere traffic-light queue lengths | No current measurements | 48 ms | JSON | 134 B | WARN | No data, but it might not be needed / used in the project |
| Tampere CKAN package | 5 resources; GeoJSON listed | 266 ms | JSON | 22.0 kB | PASS | Good |
| Tampere parking GeoJSON | 3,211 features; valid geometries 3,211/3,211 | 188 ms | JSON | 3.63 MB | PASS | Good |

Live snapshot from 2026-10-21: 10 PASS, 3 WARN, 0 FAIL. Values and response times may change on rerun.

## 4. Technologies

| Area | Technology | Version | Reason |
|---|---|---|---|
| Core language | C++ | C++20 | Backend uses `std::chrono` time zone support, math library uses `std::span` and `<numbers>` |
| Build system | CMake, Ninja, MinGW-w64 GCC | CMake ≥ 3.21, Ninja ≥ 1.12.1, GCC 13.1.0 | |
| Deployment | `windeployqt` (`parkere_deploy` target), static libgcc/libstdc++/winpthread | Qt 6 | Executable runs without a Qt or MinGW installation |
| UI framework | Qt: Core, Gui, Qml, Quick, Location, Positioning | ≥ 6.5 (developed with 6.11.3) | See section 5.8 |
| Map | Qt Location `osm` plugin, tiles from tile.openstreetmap.org | Qt ≥ 6.5 | See section 5.8 |
| HTTP client | cpp-httplib (single header, included in `src/api/`) | 0.64.0 | |
| JSON | nlohmann/json (single header, included in `src/api/`) | 3.12.0 | |
| TLS and compression | OpenSSL (linked statically), zlib; built with vcpkg | | Needed by cpp-httplib for HTTPS and gzip responses |
| Unit testing | GoogleTest (fetched with CMake `FetchContent`), CTest | GoogleTest 1.14.0 | |
| Version control | Git, GitHub | Feature branches merged to `develop` through pull requests; | |
| Documentation | Doxygen + Graphviz (`math_api_docs` target), clang-uml (`math_uml` target) | Optional | Automated documentation of the math library |
| AI tools | | | See section 7 |

## 5. Architecture

### 5.1 Main components

The application has a layered structure. The UI is at the top, the backend under it, the math library and shared domain types below the backend, and third-party libraries and external services at the bottom. Dependencies point downwards. The only exception is the interface between the UI and the backend (see below).

![Component diagram](../media/screenshots/component_diagram.png)

The application is built from five CMake targets:

| Component | Type | Contents |
|---|---|---|
| `parkere` | Executable | UI (`model/`, `controller/`, `view/`) and `main.cpp` |
| `parkere_backend` | Static library | Integration layer between external data and the UI: `api`, `app`, `history`, `ports`, `adapters` |
| `parkere_math` | Static library | Occupancy estimation engine and its interfaces (section 5.3.1) |
| `parkere_domain` | Header-only library | Types shared by the UI and the math library: `GeoPoint`, `ParkingPolygon`, `FacilityRef` |
| `parkere_api` | Static library | HTTP and JSON: cpp-httplib, nlohmann/json, OpenSSL, zlib |

**UI.** The UI follows the Model-View-Controller pattern. The View (QML files) calls `Q_INVOKABLE` methods of the Controller (`MapController`) and binds to the properties and signals of the Models. The Controller handles user actions, updates the Models and gets its data through two interfaces, `IParkereAPI` and `ICitySelector`. The UI uses Qt Quick, Qt Location and Qt Positioning, and the map tiles come from OpenStreetMap.

**Interface between the UI and the backend.** `IParkereAPI` and `ICitySelector` are defined on the UI side (`src/model/`), and the backend implements them. So the backend depends on an interface owned by the UI, not the other way round. In the midterm design, a proxy between the UI and the backend was left as an open question. A proxy was not needed, because the backend implements the interface that the UI expects directly. The interfaces use only `std::` types, so the backend does not depend on Qt.

**Backend.** The backend uses a ports-and-adapters structure:

- `api`: `ParkereAPI` implements `IParkereAPI` for one city and acts as a facade for the rest of the backend. The application supports two cities, Helsinki and Tampere. Helsinki was added because Tampere has no working live data on vehicle counts, while Helsinki has such a data source (it is not used in the current version). `CityParkereAPI` holds one `ParkereAPI` per city, implements both `IParkereAPI` and `ICitySelector`, and forwards each call to the selected city.
- `app`: application logic. `OccupancyEstimationService` collects the data through the ports, builds the input for the math library (`WeightsProvider`, `StepInputAssembler`), runs the estimation and converts the result for the UI (`EstimateProjector`, `ScoreLevelPolicy`).
- `history`: `IEstimateHistoryStore` and its in-memory implementation store the calculated estimates.
- `ports`: interfaces that the application logic needs from the outside world: `IPolygonSource`, `ISensorCatalog`, `IFlowSource`, `IDayContextProvider`, `IClock` and `IHttpClient`.
- `adapters`: concrete implementations of the ports. Each adapter fetches data from one external service through `IHttpClient` and converts it to the backend's internal types.

The midterm design described this as a `DataSource` interface using the Strategy pattern. The idea stayed the same, so adapters can be swapped, and a new data source can be added without changing the application logic. In the implementation, the single `DataSource` interface was split into several smaller port interfaces, one for each kind of data.


**Math library and domain types.** `parkere_math` calculates the occupancy estimates. It depends only on `parkere_domain`, not on the backend or Qt, so it can be built and tested on its own.

**External services.** The adapters use the following services: Tampere GeoServer WFS (Tampere parking areas), Digitraffic TMS (Tampere traffic sensors and volumes), Helsinki WFS (Helsinki parking areas), the Helsinki traffic API (Helsinki traffic volumes), the Fintraffic parking API (parking facilities in both cities) and Nager.Date (public holidays). Data sources are described in more detail in section 3.2.

**Composition root.** `main.cpp` is the only place that knows the concrete classes. It creates the adapters, builds one backend for each city, combines them with `CityParkereAPI`, creates the Models and the Controller and passes them to QML. The rest of the code depends only on interfaces.

### 5.2 Interaction example

An interaction where the user sets the date and time in the user interface, which results in the occupancy estimates updating.

![Sequence diagram](../media/screenshots/sequence_set_time.png)

Changing the time does not call the external APIs. The estimates are read from the in-memory history. If there is no estimate for the selected time, the latest estimate is returned.

### 5.3 Class diagrams

#### 5.3.1 Class diagram of the UI

![UI class diagram](../media/screenshots/ui_class_diagram.png)

`MapController` is the only class in the UI that uses the backend, and it uses it only through the `IParkereAPI` and `ICitySelector` interfaces. It handles the user actions coming from QML and updates the six Models. The Models do not know about the Controller or the backend. They only hold data and state, and QML binds to their properties and signals. `MockParkereAPI` implements `IParkereAPI` with generated test data, so the UI could be developed before the real backend was ready. `IParkereAPI` notifies its listeners with a `DataStatus` value when a data update finishes (Observer pattern). The diagram shows only the public methods that matter for the architecture.

#### 5.3.2 Class diagram of the backend

![Backend class diagram](../media/screenshots/backend_class_diagram.png)

`ParkereAPI` implements `IParkereAPI` for one city. `CityParkereAPI` implements both `IParkereAPI` and `ICitySelector` and forwards each call to the `ParkereAPI` of the selected city.

When the UI calls `requestUpdate()`, `ParkereAPI` starts a background thread. On the first update the thread calls `OccupancyEstimationService::initialize()`, which loads the parking polygons and sensors and builds the estimation engine. After that each update calls `onTick()`. When the update finishes, `ParkereAPI` notifies its listeners with a `DataStatus` value (Observer pattern).

`OccupancyEstimationService` reads the data only through the ports in `EstimationPorts`. For each 5-minute time bin it:

1. fetches the traffic flows and the day type,
2. builds the engine input with `StepInputAssembler`, using the sensor-to-polygon weights from `WeightsProvider`,
3. runs the math library's `EstimationEngine`,
4. converts the result into a `BinSnapshot` with `EstimateProjector`,
5. stores the snapshot in `IEstimateHistoryStore`.

`ParkereAPI` answers the UI's queries (`estimateFor`, `trafficStations`, `dailyProfile`) by reading the history and does not calculate anything itself. Writing and reading are therefore separated through the history store.

`ScoreLevelPolicy` turns a score into a backend occupancy level (`Low`, `Medium`, `High`, `Full`, with thresholds 40, 70 and 92). `ParkereAPI` converts these into the UI levels (`LikelyFree`, `FillingUp`, `LikelyFull`).

The adapters implement the ports, and all of them except `SystemClock` fetch their data through `IHttpClient`. `HelsinkiTrafficSource` implements two ports (`ISensorCatalog` and `IFlowSource`). `FintrafficFacilitySource` has no port, and `ParkereAPI` uses it directly.

#### 5.3.3 Class diagram of Math library
The math library consists of multiple interfaces and solutions, forming a comprehensive library for all necessary calculations.

```mermaid
classDiagram
    class EstimationEngine
    class EngineConfig
    class ImputationPolicy
    class StepInput
    class StepResult
    class EngineState
    class IFlowNormalizer
    class RateToCountNormalizer
    class ISensorPolygonMapper
    class DirectionalKernelMapper
    class SensorPolygonWeights
    class WeightEntry
    class IBaselineModel
    class ProfileBaselineModel
    class BaselineTable
    class IStateEstimator
    class AccumulatingEstimator
    class ILastGoodFlowStore
    class InMemoryLastGoodFlowStore
    class RawFlowObservation
    class DirectedSensor
    class FlowObservation
    class DataQuality
    class TimeBin
    class DayType
    class Gaussian
    class PolygonState
    class PolygonEstimate
    class Provenance
    class ParkingPolygon
    class GeoPoint
    class FacilityRef
    class Error
    class Result

    EstimationEngine --> IFlowNormalizer
    IFlowNormalizer <|.. RateToCountNormalizer
    IFlowNormalizer --> FlowObservation
    EstimationEngine --> SensorPolygonWeights
    ISensorPolygonMapper <|.. DirectionalKernelMapper
    DirectionalKernelMapper --> SensorPolygonWeights
    DirectionalKernelMapper --> DirectedSensor
    DirectionalKernelMapper --> ParkingPolygon
    SensorPolygonWeights o-- WeightEntry
    EstimationEngine --> IBaselineModel
    IBaselineModel <|.. ProfileBaselineModel
    ProfileBaselineModel --> BaselineTable
    EstimationEngine --> IStateEstimator
    IStateEstimator <|.. AccumulatingEstimator
    EstimationEngine --> ILastGoodFlowStore
    ILastGoodFlowStore <|.. InMemoryLastGoodFlowStore
    StepInput o-- RawFlowObservation
    StepInput --> TimeBin
    StepInput --> DayType
    RawFlowObservation --> DataQuality
    RawFlowObservation --> TimeBin
    FlowObservation --> DataQuality
    FlowObservation --> TimeBin
    FlowObservation --> Gaussian
    EstimationEngine --> StepInput
    EstimationEngine --> EngineConfig
    EstimationEngine --> ImputationPolicy
    EstimationEngine --> Result
    EstimationEngine --> EngineState
    EstimationEngine --> StepResult
    EngineState o-- PolygonState
    StepResult o-- EngineState
    StepResult o-- PolygonEstimate
    PolygonEstimate --> TimeBin
    PolygonEstimate --> Gaussian
    PolygonEstimate --> Provenance
    ProfileBaselineModel --> ParkingPolygon
    ParkingPolygon --> GeoPoint
    ParkingPolygon o-- FacilityRef
    Result --> Error
```


### 5.4 Information flow and internal interfaces

#### 5.4.1 Information flow of the software
The backend fetches parking and traffic data from external APIs and uses it to calculate occupancy estimates for the parking areas. The application has no database. The calculated estimates are stored in memory (`InMemoryEstimateHistory`), and the Parkere API reads them from there when the UI asks for them.

```mermaid
flowchart LR
    TrafficAPI[Traffic data APIs] --> TrafficSources[Backend traffic data sources]
    ParkingAPI[Parking data] --> ParkingSources[Backend parking data sources]
    TrafficSources --> TrafficValues[Traffic observations]
    TrafficSources --> Sensors[Directed sensor metadata]
    ParkingSources --> ParkingPolygons[Parking polygons]
    TrafficValues --> Normalizer[Rate-to-count normalization]
    Sensors --> Mapper[Sensor-to-polygon mapping]
    ParkingPolygons --> Mapper
    Mapper --> Weights[Attribution weights]
    Normalizer --> Engine[Estimation engine]
    Weights --> Engine
    Baseline[Resident baseline] --> Engine
    PreviousState[Previous estimate state] --> Engine
    Engine --> Estimates[Per-polygon estimates]
    Estimates --> History[In-memory estimate history]
    History --> BackendAPI[Parkere API]
    BackendAPI --> UI[Map and parking UI]
```

#### 5.4.2 Internal interfaces

The diagram shows the internal interfaces of the application and which components provide and require them. A component that provides an interface is connected to it with a solid line. A component that requires an interface points to it with a dashed arrow, and the arrow's label tells what information flows through the interface.

![Internal interfaces](../media/screenshots/internal_interfaces.png)

Most interfaces follow the dependency direction from the UI towards the external services. `UpdateListener` is the exception: `MapController` registers a callback, and `ParkereAPI` calls it with a `DataStatus` value when an update finishes (Observer pattern).

The table lists each interface, where it is defined, which component requires it, which component provides it and what information flows through it. Implementations in parentheses exist but are not wired in `main.cpp`.

| Interface | Defined in | Required by | Provided by | Information |
|---|---|---|---|---|
| `Q_INVOKABLE` methods | `controller/MapController.h` | QML (View) | `MapController` | User actions: area selection, time, city, layers, refresh |
| `Q_PROPERTY`, signals, roles | `model/*.h` | QML (View) | The six Models | Areas, estimates, selection, status, layer visibility |
| `IParkereAPI` | `model/IParkereAPI.h` | `MapController`, `CityParkereAPI` | `CityParkereAPI`, `ParkereAPI`, (`MockParkereAPI`) | `ParkingArea`, `OccupancyEstimate`, `TrafficStation`, `ParkingFacility`, `DailyProfile` |
| `ICitySelector` | `model/ICitySelector.h` | `MapController` | `CityParkereAPI` | City name |
| `UpdateListener` | `model/IParkereAPI.h` (`std::function`) | `ParkereAPI` (calls it) | `MapController` (registers it) | `DataStatus` |
| `IEstimateHistoryStore` | `backend/history/` | `OccupancyEstimationService` (writes), `ParkereAPI` (reads) | `InMemoryEstimateHistory` | `BinSnapshot` |
| `IPolygonSource` | `backend/ports/` | `OccupancyEstimationService` | `TamperePolygonSource`, `HelsinkiPolygonSource` | `ParkingPolygon` |
| `ISensorCatalog` | `backend/ports/` | `OccupancyEstimationService` | `DigitrafficSensorCatalog`, `HelsinkiTrafficSource` | `DirectedSensor` |
| `IFlowSource` | `backend/ports/` | `OccupancyEstimationService` | `DigitrafficFlowSource`, `HelsinkiTrafficSource` | `RawFlowObservation` |
| `IDayContextProvider` | `backend/ports/` | `OccupancyEstimationService` | `HolidayDayContextProvider` | `DayType` |
| `IClock` | `backend/ports/` | `OccupancyEstimationService` | `SystemClock` | Current time |
| `IHttpClient` | `backend/ports/` | Adapters | `HttplibHttpClient` | HTTP response body as text |
| `ISensorPolygonMapper` | `math/attribution/` | `WeightsProvider` | `DirectionalKernelMapper` | `SensorPolygonWeights` |
| `IFlowNormalizer`, `IBaselineModel`, `IStateEstimator`, `ILastGoodFlowStore` | `math/` | `EstimationEngine` | `RateToCountNormalizer`, `ProfileBaselineModel`, `AccumulatingEstimator`, `InMemoryLastGoodFlowStore` | Flow observations, baseline, polygon state, last good observation |

### 5.5 Components and responsibilities

| Component | Responsibility |
|---|---|
| View (QML) | Shows the map, lists, panels and controls. Passes user actions to the Controller. |
| Controller (`MapController`) | Handles user actions, gets data from `IParkereAPI` and updates the Models. |
| Models | Hold the data and state that the View shows: areas, facilities, traffic stations, selection, status, layers. |
| Backend `api` | Implements `IParkereAPI`. Starts updates and answers the UI's queries. Selects the city. |
| Backend `app` | Runs the estimation for each time bin: collects the data, runs the math library, stores the result. |
| Backend `history` | Stores the calculated estimates in memory. |
| Backend `ports` | Interfaces for data the backend needs from outside. |
| Backend `adapters` | Fetch data from the external services and convert it to the backend's types. |
| Math library | Calculates the occupancy estimates from traffic data and parking areas. |
| Domain | Data types shared by the UI and the math library. |
| `parkere_api` | HTTP requests and JSON parsing. |
| `main.cpp` | Creates all objects and connects them. |

### 5.6 Internal structure of the components

**View.** `Main.qml` builds the window from the other QML files, passes the Controller and the Models to them and has the city selector. `ParkingMap.qml` draws the areas as polygons coloured by occupancy, and also the parking facilities and traffic stations. `ControlBar.qml` has the time selection, the traffic layer toggle and the refresh button. `FilterPanel.qml` has the search, filters and the choice between areas and facilities. `ParkingAreaList.qml` and `ParkingFacilityList.qml` show the filters and lists. `AreaDetailsPanel.qml` and `FacilityDetailsPanel.qml` show the selected item. `StatusBanner.qml` shows loading and errors.

**Controller.** `MapController::start()` sets the selected time to the current hour and calls `refresh()`. `refresh()` sets `StatusModel` to loading and calls `requestUpdate()`. When the backend reports the result, the Controller moves it to the UI thread, updates the status and reloads areas, facilities, estimates and traffic stations. If the update failed, the previous data stays on screen. When the user changes the time, the Controller asks new estimates and traffic stations for that time. When the user changes the city, the Controller clears the Models and starts a new update.

**Models.** `ParkingAreaListModel` combines areas and their estimates into rows and also handles filtering by search text, zone and payment type. `ParkingFacilityListModel` and `TrafficStationListModel` are simple lists. `SelectionModel`, `StatusModel` and `MapLayersModel` hold single values that QML binds to.

**Backend.** `requestUpdate()` runs the update in a background thread, so the UI does not freeze. The first update loads the areas and sensors. Every update then fetches the traffic data, runs the estimation and stores the result in the history (section 5.3.2). After that it fetches the parking facilities and notifies the listeners. The UI's queries only read the history.

**Math library.** `EstimationEngine::step()` takes the traffic observations of one time bin and the previous state, and returns the new state and an estimate for each area (section 5.9.1).

### 5.7 Third-party libraries and where they are used

| Library / service | Used in | Purpose |
|---|---|---|
| Qt Quick, Qt Qml | View, Models, Controller | UI and data binding |
| Qt Location, Qt Positioning | `ParkingMap.qml` | Map, polygons and coordinates |
| OpenStreetMap tiles | `ParkingMap.qml` | Map background |
| cpp-httplib | `HttplibHttpClient` | HTTP requests |
| nlohmann/json | Adapters | JSON parsing |
| OpenSSL, zlib | cpp-httplib | HTTPS and compressed responses |
| GoogleTest | `tests/` | Unit tests |
| Tampere GeoServer, Helsinki WFS | Polygon adapters | Parking areas |
| Digitraffic TMS, Helsinki traffic API | Traffic adapters | Traffic sensors and volumes |
| Fintraffic parking API | `FintrafficFacilitySource` | Parking facilities |
| Nager.Date | `HolidayDayContextProvider` | Public holidays |

### 5.8 Design decisions and rationale
This chapter covers design choices and provides insight to the rationale behind the design.

#### 5.8.1 UI architecture: Model-View-Controller
For the UI architecture, the group decided to use MVC. It separates the application into three main logical components: **model**, **view** and **controller**.
This makes the code base easy to maintain. The **model** can be tested separately from the user interface. A big advantage is that the components of MVC can be developed simultaneously. In our case, this matters most
at the boundary between the UI and the backend. Since the **controller** depends only on the **IParkereAPI** interface, the UI can be developed against **MockParkereAPI** while the backend is still being implemented. 

In Parkere, the **view** consists of the QML files, such as **ParkingMap.qml** etc. **The controller** is **MapController**, which handles all user actions such as selecting a parking area, changing the date and time and filtering and toggling map layers. 
**The model** consists of C++ classes that hold the data and the state of the UI, such as **ParkingAreaListModel** etc. The UI forms a layer on top of the backend described in section **5.1**, and the **controller** is the only part of the UI that calls the backend. 

In our initial sketch, the data combiner was connected directly to the map view of the UI , and there was no **controller**. 
We abandoned this approach because the data side would have depended on the user interface, and there was no clear place to handle user actions. MVC solves both problems. The backend does not know about the UI, and all user actions go through the **controller**.

To keep the structure intact, we follow these dependency rules:

- The View may depend on the Controller and the Models.
- The Controller may depend on the Models and `IParkereAPI`.
- The Models depend on neither the Controller nor the View.
- Nothing depends on the View.
  
#### 5.8.2 UI technology: Qt Quick
For the UI development we decided to use Qt Quick. It works well with C++ applications and is widely considered the "industry standard". Qt Quick uses QML, which is a declarative language that allows user interfaces to be described in terms of their visual components and how they interact and relate with one another. It is a highly readable language that was designed to enable components to be interconnected in a dynamic manner, and it allows components to be easily reused and customized within a user interface.
#### 5.8.3 Map base: OpenStreetMap via Qt Location
OSM is a great choice for this project since it is free, and there is no API-key needed. OSM works great with Qt. MapPolygon is good to have and it works perfectly to picture the parking area. 
The map is centered on Helsinki when the application is opened, and on the selected city when the user changes it.
#### 5.8.4 Interface between UI and backend: IParkereAPI
The UI depends only on the `IParkereAPI` interface, not on the backend classes. The backend implements the interface, and the implementation is chosen only in `main.cpp`.
During development the UI used a mock implementation with test data, so the UI could be built before the backend was ready. The mock is no longer used.

### 5.9 Software overview call diagrams
The overall software calls are straightforward with data being requested by ParkereAPI by callers, like UI components.

#### 5.9.1 Math-library estimation sequence (overview)
The caller of the math library provides the engine with an input of what is needed along with state information. The call is generally requested on software opening or when providing other filters or requirements on the estimate for example, time data to see estimates for a later time.

The math library estimation engine flow is as in the following diagram

```mermaid
sequenceDiagram
    actor Caller
    participant Engine as EstimationEngine
    participant Weights as SensorPolygonWeights
    participant Normalizer as IFlowNormalizer
    participant Store as ILastGoodFlowStore
    participant Estimator as IStateEstimator
    participant Baseline as IBaselineModel

    Caller->>Engine: step(input, previousState)
    Engine->>Weights: expectedFlows()
    Weights-->>Engine: expected sensor-direction keys
    Engine->>Normalizer: normalize(good raw observations, time bin)
    Normalizer-->>Engine: Result of count observations
    loop each expected flow
        Engine->>Engine: classify as good, faulty, or missing
        opt faulty or missing input
            Engine->>Store: lastGood(flow key)
            Store-->>Engine: prior observation or none
            Engine->>Engine: carry, inflate variance, or drop flow
        end
    end
    loop each parking polygon
        Engine->>Estimator: advance(previous state, arrivals, departures)
        Estimator-->>Engine: next polygon state
        Engine->>Baseline: residentChange(polygon, bin, day type)
        Baseline-->>Engine: resident-change estimate
        Engine->>Engine: calculate demand, free spaces, and provenance
    end
    opt entire step succeeds
        Engine->>Store: recordGood(current good observations)
    end
    Engine-->>Caller: Result of next state and polygon estimates, or error
```

## 6. Division of labour

### 6.1 Prototype and initial design

| Member | Prototype and initial design |
|---|---|
| Tatu Paukkeri | Figma prototype: views, transitions between them |
| Atte Toivanen | Design document: chapters 1 - 6 |
| Pietari Vähäkuopus | Design document: chapter 5 |
| Otto Palmgren | GitHub repository setup, API testing, design document section 3.4 |

### 6.2 Responsibilities 2nd phase

| Member | Components / subsystems |
|---|---|
| Tatu Paukkeri | UI (view) |
| Atte Toivanen | UI (model, view, controller) |
| Pietari Vähäkuopus | |
| Otto Palmgren | Math library backend, further API testing |

### 6.3 Contributions

**Atte Toivanen**
- Design document
- UI base: OSM map, data types, `IParkereAPI`, `MockParkereAPI`
- `MapController` and the Models
- Street-address names for Helsinki parking areas, map opening location

**Tatu Paukkeri**
- Figma prototype
- QML views: `AreaDetailsPanel`, `StatusBanner`, `ParkingAreaList`, `FilterPanel`, `ControlBar`
- Parking areas as polygons on the map, traffic layer
- Date selection, View–Controller wiring, map centering on click

**Otto Palmgren**
- Repository, build system, CI and deployment
- API testing scripts
- Math library
- Backend: adapters, estimation service, history, `ParkereAPI`
- Helsinki and Fintraffic data, city selection
- Connecting the backend to the UI
- Unit tests, Doxygen documentation, README

**Pietari Vähäkuopus**
- Design document: chapter 5 and diagrams
- API layer: cpp-httplib and nlohmann/json

### 6.4 Deviations from the planned division of labour

## 7. Use of AI tools


| Member | Tool | Used for | How the output was used |
|---|---|---|---|
| Atte Toivanen | Claude (Anthropic) | Markdown template for this document; drafting the design document from the group's topic and data sources; checking API documentation (formats, endpoints, authentication) | Reviewed, edited and completed by the group. 
2nd phase: ParkingTypes.h, IParkereAPI.h, MockParkereAPI, MapController and models, initial scratch of the UI|
| Tatu Paukkeri | Figma agent, Figma Make, GitHub Copilot (Automatic model selection) | Drafting the first design of the application from the group's topic and data sources (Figma AI); creating the prototype from the design and design document (Figma AI); help with creating the UI (Copilot) | Reviewed and edited by the group |
| Pietari Vähäkuopus | [tool / none] | | |
| Otto Palmgren | Claude, GitHub copilot (Automatic model selection) | Claude for some templating / planning API sources. Copilot for helping with demo script generation, along with default inline coding help tools | In python scripts that were used for API testing |
||| Template file generation, helping with API scripting ||

<!-- Be specific: which parts were AI-assisted, what prompts were used in general terms, and what you changed. Keep logs/prompts available in case the TA asks. -->

## 8. Self-evaluation
| Feature | Status  |
|---|---|
| OSM map of Helsinki and Tampere, city selection | Done |
| Parking areas as polygons on the map | Done |
| Area details: payment type, paid hours, maximum parking time, permit | Done |
| Parking facilities and their free spaces | Done |
| Filtering by name, zone and payment type | Done |
| Traffic layer | Done |
| Loading and error status | Done |
| Occupancy estimate | Done, but not fully reliable |
| Changing the date and time | Done, but if there is no estimate for the selected time, the latest estimate is shown |
| Weather data | Not done |
| Daily occupancy chart | Not done |

### 8.1 Sticking to the original design
The UI was implemented according to the MVC design described in section 5. The classes were named as planned, and the dependency rules hold in the code. 
The model does not refer to the Controller or the View, and the Controller only knows the "ParkereAPI" interface. 

"MockParkereAPI" was also implemented as planned. This allowed the UI to be developed even if the real backend was not ready. 

The layered structure from section 5.1 has held as well. 

For the math library, the initial idea of estimation formulas and the general design plan was followed. This allowed for easier implementation during this phase. The math library is a separate component, being usable as-is. The library has some shared classes that are used. And the flow of data out of the library is from a single point, providing easy usage for callers.

Also a test script was created in `main.cpp` to demo the functionality of the math library and to demonstrate the calling syntax.

In addition there was unit testing created for the library.

### 8.2 Implementing features according to the plan

For the math library the feature implementation has proceeded incrementally, starting from basic formulations and classes to creating more of the necessary logic components and formulas needed for the estimations.

### 8.3 Changes to the original design

- **Helsinki.** The Tampere traffic-light API returned no measurement data, so Tampere has no working live data on vehicle counts. Helsinki has such data, so Helsinki was added as a second city.
- **Backend structure.** The single `DataSource` interface (Strategy pattern) was split into several smaller port interfaces, one for each kind of data (section 5.1).
- **Weather data and daily chart.** Not implemented, because there was not enough time.
- **Occupancy estimate.** There was not enough time to make the estimate fully reliable. It is still shown, but it became a smaller part of the application. The UI focuses on other information about the areas, such as payment type, paid hours and maximum parking time.
- **Filtering.** There is no separate `ParkingAreaFilterModel`. Filtering is done in `ParkingAreaListModel`.
- **MockParkereAPI.** It only provided test data and was used to build the UI at the start. It is no longer used, because the UI now uses the real backend.
