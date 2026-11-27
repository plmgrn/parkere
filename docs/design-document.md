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
|2|Use case and data sources|
|3|Technologies|
|4|Architecture|
|5|Division of labour|
|6|Use of AI tools|
|7|Self-evaluation|

## 1. Overview

Parkere is a map-based desktop application that helps a driver decide where to park in Helsinki or Tampere. It shows the city's parking areas on a map. The information shown for an area depends on the city and source: available details include payment rules, schedules, maximum parking time and, for Helsinki, permit information. The map also shows parking facilities and free-space counts when Fintraffic provides a utilization report.

The application displays an occupancy estimate where the available inputs allow one; otherwise, it shows that no estimate is available. The levels are "LIKELY FREE", "FILLING UP" and "LIKELY FULL". This implementation has no direct street-parking occupancy feed, so it estimates occupancy by combining parking-area data with traffic volumes from Digitraffic (Tampere) and the City of Helsinki's traffic counters (Helsinki). The estimate is indicative and has not been validated as a reliable measure of actual occupancy, so it is a smaller part of the application.

## 2. Use case and data sources

### 2.1 Use case

1. The user opens the application. The map shows the parking areas of Helsinki. The user can switch the city to Tampere.
2. The user clicks a parking area. The detail panel shows available payment rules, schedules and maximum parking time. Helsinki permit information is shown when provided. The panel also shows the occupancy estimate.
3. The user filters the map by name and, in Tampere, payment type. A zone filter is implemented, but no live zone values are currently supplied.
4. The user switches to parking facilities and sees free-space counts when a utilization report is available.
5. The user turns on the traffic layer to see the measurement stations and their traffic volumes.

### 2.2 Data sources

| Data source | Data used | Format | Credentials sent by the application | Notes |
|---|---|---|---|---|
| Tampere parking areas (City of Tampere, GeoServer WFS) | Parking area polygons and attributes | GeoJSON via WFS | No credentials | Requested in WGS84 (EPSG:4326). The publisher's current data date and license have not been verified here. |
| Helsinki parking areas (City of Helsinki, kartta.hel.fi WFS) | Parking area polygons and attributes | GeoJSON via WFS | No credentials | Requested in WGS84, in pages of 1000 features. The publisher's current data date has not been verified here. |
| Digitraffic TMS (Fintraffic) | Tampere: sensor stations, directions and fixed-window vehicle counts | JSON | No credentials (`Digitraffic-User` header sent) | The application selects stations in its configured Tampere area; this is not a city-wide coverage guarantee. |
| Helsinki traffic counters (City of Helsinki LAM API) | Helsinki: counting points, directions and hourly vehicle counts | JSON | No credentials | The adapter requests hourly records. The API's retention window has not been verified here. |
| Fintraffic parking API | Parking facilities: location, capacity, reported free spaces | JSON | No credentials | Facilities are selected for Helsinki or Tampere. Free-space values are present only when a matching utilization report is returned. |
| Nager.Date | Public holidays in Finland | JSON | No credentials | Used to pick the day type (weekday, Saturday, Sunday or holiday). |

The midterm plan also had FMI weather data and the Tampere traffic-light API. They are not used. During the group's earlier API testing, the traffic-light API did not return usable measurement data, and there was not enough time to add weather data.

### 2.3 Combining the data

The data is combined by location and time.

**Location.** Each traffic sensor has a position and a driving direction. A vehicle heading towards a parking area is a possible arrival, and a vehicle heading away from it is a possible departure. The weight of a sensor for an area is larger when the area is close to the sensor, lies in the driving direction and has a large capacity. An area's estimate can incorporate weighted contributions from multiple sensors, rather than only the nearest one.

**Time.** Traffic is handled in 5-minute time bins. For each bin, the backend sums the weighted arrivals and departures of each area. The Math library supports a resident-profile adjustment, but the application currently supplies an empty baseline table, so no such adjustment is applied.

**Score.** The UI displays an availability score from 0 to 100 and a corresponding level: likely free, filling up or likely full. It does not display a counted number of free spaces. An area without a known capacity gets no score.

The details of the calculation are in `docs/parkere-math-design.md`.

## 3. Technologies

| Area | Technology | Version | Reason |
|---|---|---|---|
| Core language | C++ | C++20 | Backend uses `std::chrono` time zone support, math library uses `std::span` and `<numbers>` |
| Build system | CMake, Ninja, MinGW-w64 GCC | CMake ≥ 3.21; Ninja and MinGW-w64 configured through `CMakePresets.json` | |
| Deployment | `windeployqt` (`parkere_deploy` target), static libgcc/libstdc++/winpthread | Windows deployment bundle | The bundle includes Qt runtime components; no separate Qt or MinGW installation is required. |
| UI framework | Qt: Core, Gui, Qml, Quick, Location, Positioning | Configured through `CMakePresets.json` | See section 4.7.2 |
| Map | Qt Location `osm` plugin, tiles from tile.openstreetmap.org | Configured through `CMakePresets.json` | See section 4.7.3 |
| HTTP client | cpp-httplib (single header, included in `src/third_party/`) | 0.64.0 | |
| JSON | nlohmann/json (single header, included in `src/third_party/`) | 3.12.0 | |
| TLS and compression | OpenSSL (linked statically), zlib; built with vcpkg | | Needed by cpp-httplib for HTTPS and gzip responses |
| Unit testing | GoogleTest (fetched with CMake `FetchContent`), CTest | GoogleTest 1.14.0 | |
| Version control | Git, GitHub | Feature branches merged to `develop` through pull requests; | |
| Documentation | Doxygen + Graphviz (`math_api_docs` target), clang-uml (`math_uml` target) | Optional | Automated documentation of the math library |
| AI tools | | | See section 6 |

Where the libraries are used: Qt Quick and Qt Qml in the View, Models and Controller; Qt Location and Qt Positioning in `ParkingMap.qml`; cpp-httplib in `HttplibHttpClient`; nlohmann/json in the adapters; GoogleTest in `tests/`. The external services are listed in section 2.2.

## 4. Architecture

### 4.1 Main components

The application has a layered structure. The UI is at the top, the backend under it, the math library and shared domain types below the backend, and third-party libraries and external services at the bottom. The UI and backend depend on a separate shared contract (see below).

```mermaid
flowchart TB
    UI[UI: View, Controller, Models] --> Contract[Shared contract]
    UI --> Domain[Domain types]
    Contract --> Domain
    Domain --> Common[Common types]
    BackendAPI[Backend API] --> Contract
    BackendAPI --> App[Backend application]
    App --> Math[Math modules]
    App --> History[Estimate history]
    App --> Ports[Backend ports]
    Adapters[Data adapters] --> Ports
    Adapters --> HTTP[HTTP helpers]
    Math --> Domain
    Math --> Common
```

The main CMake targets are:

| Component | Type | Contents |
|---|---|---|
| `parkere` | Executable | UI (`model/`, `controller/`, `view/`), composition root, and shared contract |
| `parkere_backend` | Interface library (aggregate) | Aggregates the compiled backend API, app, history and adapter targets |
| `parkere_math` | Interface library (aggregate) | Links the compiled Math module targets |
| `parkere_domain` | Interface library | Qt-free domain values shared by the UI, backend, and Math |
| `parkere_contract` | Interface library | Qt-free API interfaces and DTOs shared by Controller and backend |
| `parkere_common` | Interface library | Standard-library types shared by backend and Math |
| `parkere_http` | Static library | HTTP helpers and OpenSSL/zlib integration |
| `parkere_vendor_headers` | Interface library | Bundled cpp-httplib and nlohmann/json include path |

**UI.** The UI follows the Model-View-Controller pattern. The View (QML files) calls `Q_INVOKABLE` methods of the Controller (`MapController`) and binds to the properties and signals of the Models. The Controller handles user actions, updates the Models and gets its data through the shared contract interfaces, `IParkereAPI` and `ICitySelector`. The UI uses Qt Quick, Qt Location and Qt Positioning, and the map tiles come from OpenStreetMap.

**Interface between the UI and the backend.** `IParkereAPI`, `ICitySelector`, and the Qt-free DTOs are defined in `src/contract/`. The Controller and backend depend on this shared boundary; backend implementation headers remain private to the backend target. The contract uses `std::` and shared domain types, so it does not depend on Qt.

**Backend.** The backend uses a ports-and-adapters structure:

- `api`: `ParkereAPI` implements `IParkereAPI` for one city and acts as a facade for the rest of the backend. The application supports two cities, Helsinki and Tampere. `CityParkereAPI` holds one `ParkereAPI` per city, implements both `IParkereAPI` and `ICitySelector`, and forwards each call to the selected city.
- `app`: application logic. `OccupancyEstimationService` collects the data through the ports, builds the input for the math library (`WeightsProvider`, `StepInputAssembler`), runs the estimation and converts the result for the UI (`EstimateProjector`, `ScoreLevelPolicy`).
- `history`: `IEstimateHistoryStore` and its in-memory implementation store the calculated estimates.
- `ports`: interfaces for the data and services needed by the application, including `IPolygonSource`, `IFacilitySource`, `ISensorCatalog`, `IFlowSource`, `IDayContextProvider`, `IClock` and `IHttpClient`.
- `adapters`: concrete implementations of the ports. Data adapters fetch from external services through `IHttpClient` and convert responses to backend types.

**Math library and domain types.** `parkere_math` aggregates the estimation modules. They depend on `parkere_domain` and `parkere_common`, not on the backend or Qt.

**Composition root.** `main.cpp` creates the concrete data adapters, builds one backend for each city, combines them with `CityParkereAPI`, and passes the Controller and Models to QML. Some backend classes also use concrete collaborators; the Controller depends on shared API contracts.

### 4.2 Interaction example

An interaction where the user sets the date and time in the user interface, which results in the occupancy estimates updating.

```mermaid
sequenceDiagram
    actor User
    participant View
    participant Controller as MapController
    participant Selection as SelectionModel
    participant Areas as ParkingAreaListModel
    participant API as CityParkereAPI
    participant History as Estimate history
    participant Stations as TrafficStationListModel
    User->>View: Select date and time
    View->>Controller: setSelectedTime(time)
    Controller->>Selection: setSelectedTime(time)
    Controller->>Areas: setSelectedTime(time)
    loop For each parking area
        Controller->>API: estimateFor(areaId, time)
        API->>History: at(time)
        alt No estimate at selected time
            API->>History: latest()
        end
        API-->>Controller: Estimate or no result
    end
    Controller->>Areas: setEstimates(estimates)
    Controller->>API: trafficStations(time)
    API->>History: at(time)
    History-->>API: Snapshot or no result
    API-->>Controller: Traffic stations
    Controller->>Stations: setStations(stations)
    Controller->>Selection: Refresh selected item
    Areas-->>View: Model updates
    Stations-->>View: Model updates
    Selection-->>View: Model updates
```

Changing the time does not call the external APIs. The estimates are read from the in-memory history. If there is no estimate for the selected time, the latest estimate is returned.

### 4.3 Class diagrams

#### 4.3.1 Class diagram of the UI

```mermaid
classDiagram
    class View
    class MapController
    class IParkereAPI
    class ICitySelector
    class ParkingAreaListModel
    class ParkingAreaFilterModel
    class ParkingFacilityListModel
    class TrafficStationListModel
    class SelectionModel
    class StatusModel
    class MapLayersModel

    View --> MapController
    View --> ParkingAreaFilterModel
    View --> ParkingFacilityListModel
    View --> TrafficStationListModel
    View --> SelectionModel
    View --> StatusModel
    View --> MapLayersModel
    MapController --> IParkereAPI
    MapController --> ICitySelector
    MapController --> ParkingAreaListModel
    MapController --> ParkingFacilityListModel
    MapController --> TrafficStationListModel
    MapController --> SelectionModel
    MapController --> StatusModel
    MapController --> MapLayersModel
    ParkingAreaFilterModel --|> QSortFilterProxyModel
    ParkingAreaFilterModel --> ParkingAreaListModel : source
```

`MapController` uses the backend through `IParkereAPI` and `ICitySelector`. The six source and state Models are `ParkingAreaListModel`, `ParkingFacilityListModel`, `TrafficStationListModel`, `SelectionModel`, `StatusModel` and `MapLayersModel`. `ParkingAreaFilterModel` is a proxy over the area source Model, so the UI has seven Model objects. The selected `ParkereAPI` reports update completion, and `CityParkereAPI` forwards the result to registered listeners as `DataStatus`.

#### 4.3.2 Class diagram of the backend

```mermaid
classDiagram
    class IParkereAPI
    class ICitySelector
    class CityParkereAPI
    class ParkereAPI
    class OccupancyEstimationService
    class IEstimateHistoryStore
    class IFacilitySource
    class FintrafficFacilitySource
    class EstimationPorts
    class EstimationEngine

    CityParkereAPI ..|> IParkereAPI
    CityParkereAPI ..|> ICitySelector
    ParkereAPI ..|> IParkereAPI
    CityParkereAPI --> ParkereAPI : Helsinki and Tampere
    ParkereAPI --> OccupancyEstimationService
    ParkereAPI --> IEstimateHistoryStore
    ParkereAPI --> IFacilitySource
    FintrafficFacilitySource ..|> IFacilitySource
    OccupancyEstimationService --> EstimationPorts
    OccupancyEstimationService --> EstimationEngine
```

`ParkereAPI` implements `IParkereAPI` for one city. `CityParkereAPI` implements both `IParkereAPI` and `ICitySelector` and forwards each call to the `ParkereAPI` of the selected city.

When the UI calls `requestUpdate()`, `ParkereAPI` starts a background thread. On the first update the thread calls `OccupancyEstimationService::initialize()`, which loads the parking polygons and sensors and builds the estimation engine. After that each update calls `onTick()`. When the update finishes, `ParkereAPI` notifies its listeners with a `DataStatus` value (Observer pattern).

`OccupancyEstimationService` reads the data only through the ports in `EstimationPorts`. For each 5-minute time bin it:

1. fetches the traffic flows and the day type,
2. builds the engine input with `StepInputAssembler`, using the sensor-to-polygon weights from `WeightsProvider`,
3. runs the math library's `EstimationEngine`,
4. converts the result into a `BinSnapshot` with `EstimateProjector`,
5. stores the snapshot in `IEstimateHistoryStore`.

`ParkereAPI` reads estimate, traffic and profile snapshots from history, then converts or aggregates those values for the UI contract. It also serves the loaded parking areas and facilities from its in-memory data. The estimation service writes snapshots to history; the API does not run the estimation engine.

`ScoreLevelPolicy` turns a score into a backend occupancy level (`Low`, `Medium`, `High`, `Full`, with thresholds 40, 70 and 92). `ParkereAPI` converts these into the UI levels (`LikelyFree`, `FillingUp`, `LikelyFull`).

The adapters implement the ports. `HelsinkiTrafficSource` implements both `ISensorCatalog` and `IFlowSource`. `FintrafficFacilitySource` implements `IFacilitySource`, which `ParkereAPI` accepts.

### 4.4 Information flow and internal interfaces

#### 4.4.1 Information flow of the software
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
    Baseline[Empty baseline: zero-change fallback] --> Engine
    PreviousState[Previous estimate state] --> Engine
    Engine --> Estimates[Per-polygon estimates]
    Estimates --> History[In-memory estimate history]
    History --> BackendAPI[Parkere API]
    BackendAPI --> UI[Map and parking UI]
```

#### 4.4.2 Internal interfaces

The diagram summarizes the main UI, backend and Math relationships. The table identifies each interface's definition, consumers and providers.

```mermaid
flowchart LR
    View -->|QML properties and invokables| Controller[MapController]
    Controller -->|IParkereAPI, ICitySelector| Contract
    Controller --> Models[Source and state Models]
    Proxy[ParkingAreaFilterModel] -->|source Model| Areas[ParkingAreaListModel]
    CityAPI[CityParkereAPI] -->|implements| Contract
    ParkereAPI[ParkereAPI] -->|implements| Contract
    Service[OccupancyEstimationService] -->|requires| Ports
    Adapters -->|implement| Ports
    Service -->|writes| History[Estimate history]
    API[ParkereAPI] -->|reads| History
    Service -->|runs| Math[EstimationEngine]
```

Most interfaces follow the dependency direction from the UI towards the external services. `UpdateListener` is the exception: `MapController` registers a callback, and `ParkereAPI` calls it with a `DataStatus` value when an update finishes (Observer pattern).

The table lists each interface, where it is defined, which component requires it, which component provides it and what information flows through it.

| Interface | Defined in | Required by | Provided by | Information |
|---|---|---|---|---|
| `Q_INVOKABLE` methods | `controller/MapController.h` | QML (View) | `MapController` | User actions: area selection, time, city, layers, refresh |
| `Q_PROPERTY`, signals, roles | `model/*.h` | QML (View) | Six source/state Models; `ParkingAreaFilterModel` is a proxy | Areas, estimates, selection, status, layer visibility |
| `IParkereAPI` | `contract/IParkereAPI.h` | `MapController` | `CityParkereAPI`, `ParkereAPI` | `ParkingArea`, `OccupancyEstimate`, `TrafficStation`, `ParkingFacility`, `DailyProfile` |
| `ICitySelector` | `contract/ICitySelector.h` | `MapController` | `CityParkereAPI` | City selection |
| `UpdateListener` | `contract/IParkereAPI.h` (`std::function`) | `ParkereAPI` (calls it) | `MapController` (registers it) | `DataStatus` |
| `IEstimateHistoryStore` | `backend/history/` | `OccupancyEstimationService` (writes), `ParkereAPI` (reads) | `InMemoryEstimateHistory` | `BinSnapshot` |
| `IPolygonSource` | `backend/ports/` | `OccupancyEstimationService` | `TamperePolygonSource`, `HelsinkiPolygonSource` | `ParkingAreaData` |
| `IFacilitySource` | `backend/ports/` | `ParkereAPI` | `FintrafficFacilitySource` | `ParkingFacilityData` |
| `ISensorCatalog` | `backend/ports/` | `OccupancyEstimationService` | `DigitrafficSensorCatalog`, `HelsinkiTrafficSource` | `DirectedSensor` |
| `IFlowSource` | `backend/ports/` | `OccupancyEstimationService` | `DigitrafficFlowSource`, `HelsinkiTrafficSource` | `RawFlowObservation` |
| `IDayContextProvider` | `backend/ports/` | `OccupancyEstimationService` | `HolidayDayContextProvider` | `DayType` |
| `IClock` | `backend/ports/` | `OccupancyEstimationService` | `SystemClock` | Current time |
| `IHttpClient` | `backend/ports/` | Adapters | `HttplibHttpClient` | HTTP response body as text |
| `ISensorPolygonMapper` | `math/attribution/` | `WeightsProvider` | `DirectionalKernelMapper` | `SensorPolygonWeights` |
| `IBaselineModel`, `IStateEstimator`, `ILastGoodFlowStore` | `math/baseline`, `math/estimation`, `math/engine` | `EstimationEngine` | `ProfileBaselineModel`, `AccumulatingEstimator`, `InMemoryLastGoodFlowStore` | Baseline, polygon state, last good observation |

`EstimationEngine` uses the concrete `RateToCountNormalizer`; there is no `IFlowNormalizer` interface.

### 4.5 Components and responsibilities

| Component | Responsibility |
|---|---|
| View (QML) | Shows the map, lists, panels and controls. Passes user actions to the Controller. |
| Controller (`MapController`) | Handles user actions, uses `IParkereAPI` and `ICitySelector`, and updates the Models. |
| Models | Hold the data and state that the View shows: areas, facilities, traffic stations, selection, status, layers. |
| Backend `api` | Implements `IParkereAPI` and `ICitySelector`. Starts updates and answers the UI's queries. |
| Backend `app` | Runs the estimation for each time bin: collects the data, runs the math library, stores the result. |
| Backend `history` | Stores the calculated estimates in memory. |
| Backend `ports` | Interfaces for data the backend needs from outside. |
| Backend `adapters` | Fetch data from the external services and convert it to the backend's types. |
| Math library | Calculates the occupancy estimates from traffic data and parking areas. |
| Domain | Data types shared by the UI, backend and Math. |
| Common | Standard-library result, error, unit and shared policy types. |
| `parkere_http` | HTTP helpers used by the backend adapters. |
| `main.cpp` | Creates all objects and connects them. |

### 4.6 Internal structure of the components

**View.** `Main.qml` builds the window from the other QML files, passes the Controller and the Models to them and has the city selector. `ParkingMap.qml` draws the areas as polygons coloured by occupancy, and also the parking facilities and traffic stations. `ControlBar.qml` has the time selection, the traffic layer toggle and the refresh button. `FilterPanel.qml` has the search, filters and the choice between areas and facilities. `ParkingAreaList.qml` and `ParkingFacilityList.qml` show the filters and lists. `AreaDetailsPanel.qml` and `FacilityDetailsPanel.qml` show the selected item. `StatusBanner.qml` shows loading and errors.

**Controller.** `MapController::start()` sets the selected time to the current hour and calls `refresh()`. `refresh()` sets `StatusModel` to loading and calls `requestUpdate()`. When the backend reports the result, the Controller moves it to the UI thread, updates the status and reloads areas, facilities, estimates and traffic stations. If the update failed, the previous data stays on screen. When the user changes the time, the Controller asks new estimates and traffic stations for that time. When the user changes the city, the Controller clears the Models and starts a new update.

**Models.** `ParkingAreaListModel` holds the unfiltered area rows and their estimates. `ParkingAreaFilterModel` is a `QSortFilterProxyModel` for search, zone and payment type. `ParkingFacilityListModel` and `TrafficStationListModel` hold lists; `SelectionModel`, `StatusModel` and `MapLayersModel` hold UI state. There are six source/state Models and one filter proxy.

**Backend.** `requestUpdate()` runs the update in a background thread, so the UI does not freeze. The first update loads the areas and sensors. Later updates call `onTick()`, which processes any pending complete time bins; it does not fetch traffic again when there is no new complete bin. For each processed bin, the service fetches traffic data, runs the estimation and stores the result in history (section 4.3.2). The update then fetches parking facilities and notifies listeners. Estimate, traffic and profile queries use history; area and facility queries use data held by `ParkereAPI`.

**Math library.** `EstimationEngine::step()` takes the traffic observations of one time bin and the previous state, and returns the new state and an estimate for each area. The calculation is described in `docs/parkere-math-design.md`.

### 4.7 Design decisions and rationale
This chapter covers design choices and provides insight to the rationale behind the design.

#### 4.7.1 UI architecture: Model-View-Controller
For the UI architecture, the group decided to use MVC. It separates the application into three main logical components: **model**, **view** and **controller**.
This makes the code base easy to maintain. The **model** can be tested separately from the user interface. A big advantage is that the components of MVC can be developed simultaneously. In our case, this matters most at the boundary between the UI and the backend. Since the **controller** depends on the **IParkereAPI** and **ICitySelector** interfaces, the UI can be developed against **MockParkereAPI** while the backend is still being implemented.

In Parkere, the **view** consists of the QML files, such as **ParkingMap.qml** etc. **The controller** is **MapController**, which handles all user actions such as selecting a parking area, changing the date and time and filtering and toggling map layers. 
**The model** consists of C++ classes that hold the data and the state of the UI, such as **ParkingAreaListModel** etc. The UI forms a layer on top of the backend described in section **4.1**, and the **controller** is the only part of the UI that calls the backend. 

In our initial sketch, the data combiner was connected directly to the map view of the UI , and there was no **controller**. 
We abandoned this approach because the data side would have depended on the user interface, and there was no clear place to handle user actions. MVC solves both problems. The backend does not know about the UI, and all user actions go through the **controller**.

To keep the structure intact, we follow these dependency rules:

- The View may depend on the Controller and the Models.
- The Controller may depend on the Models, `IParkereAPI` and `ICitySelector`.
- The Models depend on neither the Controller nor the View.
- Nothing depends on the View.
  
#### 4.7.2 UI technology: Qt Quick
For the UI development we decided to use Qt Quick because it integrates with the C++ application. QML is declarative: it describes visual components and their relationships, and allows UI components to be reused and customized.
#### 4.7.3 Map base: OpenStreetMap via Qt Location
The application uses Qt Location's `osm` plugin with `tile.openstreetmap.org` as its tile host. No API key is configured by the application; tile use remains subject to the provider's usage policy and attribution requirements. `ParkingMap.qml` draws parking areas using `MapPolygon`. The map opens centered on Helsinki and moves to the selected city when the user changes it.
#### 4.7.4 Interface between UI and backend: IParkereAPI
The Controller depends on the `IParkereAPI` and `ICitySelector` contracts, not on backend implementation classes. `CityParkereAPI` provides these interfaces, and `main.cpp` wires the concrete implementations.
During development the UI used a mock implementation with test data, so the UI could be built before the backend was ready. The mock is no longer used.

#### 4.7.5 Design patterns and principles

The main reasons behind the design were limited time and the need for group members to work in parallel. Because of this, the parts of the application are separated by interfaces, so that each part can be developed and tested on its own.

Design patterns used:

- **MVC** in the UI (section 4.7.1).
- **Observer:** the backend notifies `MapController` with a `DataStatus` value when an update finishes.
- **Ports and adapters:** the backend logic uses the external data only through port interfaces, and the adapters implement them.

SOLID principles:

- **Single responsibility:** components are intended to have focused responsibilities. `MapController` handles user actions and coordinates API and Model updates. Models store UI-facing state and also perform some presentation-oriented transformations, such as evaluating area payment schedules and facility occupancy levels. Each data adapter handles a specific external source.
- **Open/closed:** a new data source can be added as a new adapter without changing the estimation logic. For example, Tampere and Helsinki use different traffic sources through the same `IFlowSource` port.
- **Interface segregation:** the backend has several small port interfaces, one for each kind of data, instead of one large interface.
- **Dependency inversion:** the Controller uses shared API contracts, and the estimation service uses backend ports. `main.cpp` wires the concrete implementations.

#### 4.7.6 Backend components

The backend separates the UI-facing API, application service, estimate history and data adapters. `ParkereAPI` serves one city's data, while `CityParkereAPI` selects between the Helsinki and Tampere APIs. `OccupancyEstimationService` gathers data through ports, runs Math and stores estimates in history.

This keeps API queries and update orchestration separate from source parsing and estimation. Ports let the service use different city sources without depending on their implementations.

#### 4.7.7 Domain and shared types

The Domain module owns values shared by the UI, backend and Math, including parking geometry, area metadata and traffic values. These types use standard C++ types and contain no UI or external-I/O code. Common provides shared result, error and unit types.

Keeping shared values in one module avoids duplicate definitions and lets each layer exchange the same data without depending on another layer's implementation. `ParkingPolygon` holds geometry; `ParkingAreaData` holds names and source metadata.

## 5. Division of labour

### 5.1 Responsibilities 2nd phase

| Member | Components / subsystems |
|---|---|
| Tatu Paukkeri | UI (view) |
| Atte Toivanen | UI (model, view, controller) |
| Pietari Vähäkuopus | HTTP and JSON library selection |
| Otto Palmgren | Math library backend, further API testing |

### 5.2 Contributions

The contribution assignments below are the group's account of its work.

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
- Design document: architecture chapter and diagrams
- API layer: selecting and testing cpp-httplib and nlohmann/json

### 5.3 Deviations from the planned division of labour

There were no deviations from the planned division of labour. All work was done as agreed.

## 6. Use of AI tools

| Member | Tool | Used for | How the output was used |
|---|---|---|---|
| Atte Toivanen | Claude (Anthropic), Claude Code (Anthropic) | In the first phase, Claude was used for the initial Markdown template of this document (made the initial document headers etc) and for checking API documentation (formats, endpoints, authentication). In the second phase, Claude Code was used mainly for coding. It was given prompts about small, clearly defined parts of the application at a time, for example a single UI element, instead of larger features at once. This included ParkingTypes.h, IParkereAPI.h, MockParkereAPI, MapController and the Models, and the initial version of the UI. Claude Code was also used for the final version of this design document. The document had grown very large, and Claude Code helped remove content that was no longer needed, such as material that belonged only to the midterm submission. | All generated code and text was reviewed by me and edited where needed. |
| Tatu Paukkeri | Figma agent, Figma Make, GitHub Copilot (Automatic model selection) | Figma agent/make was used in drafting the first design of the application from the group's topic and data sources, and in creating the prototype from the design and design document. GitHub Copilot was used for generating code and debugging when creating the UI (view). Prompts targeted small parts/components/features of the application that were defined in the design document. | Generated code was reviewed and edited (when needed) by me/group |
| Pietari Vähäkuopus | None | - | - |
| Otto Palmgren | Claude, GitHub copilot (Automatic model selection) | Claude for some templating / planning API sources. Copilot for helping with demo script generation, along with default inline coding help tools. API scripting and checking diagrams, descriptions, naming and paths. Also general agentic coding workflow, where code was generated with assistance of co-pilot as was needed | In Python scripts that were used for API testing. Some source code. Some verification, scripting and troubleshooting. |


**Atte Toivanen:** The AI tools were useful. They made it easier to understand the application as a whole. On the other hand, AI produces a lot of code quickly, which can also make the code harder to understand.

**Otto Palmgren:** I feel like the general AI-assisted coding workflow is just 'today' and is mostly good. Caveats with any larger changes, tasks needing reasoning or thinking and architecture understanding. The syntax generated is fine, but I feel like such tools could not be used to create consise and cohesive software design and architecture. Good tool for low level coding, not so much for anything else. (Unless you have access to unlimited credits on some super high end model I guess)

## 7. Self-evaluation
| Feature | Status  |
|---|---|
| OSM map of Helsinki and Tampere, city selection | Done |
| Parking areas as polygons on the map | Done |
| Area details: available payment rules, schedules and maximum parking time; Helsinki permit information | Done, where source data is provided |
| Parking facilities and their free spaces | Implemented; free-space reports are not available for every facility |
| Filtering by name, zone and payment type | Implemented; payment type is available for Tampere and live zone values are absent |
| Traffic layer | Done |
| Loading and error status | Done |
| Occupancy estimate | Done, but not fully reliable |
| Changing the date and time | Done, but if there is no estimate for the selected time, the latest estimate is shown |
| Weather data | Not done |
| Daily occupancy chart | Not done |

### 7.1 Sticking to the original design
The UI was implemented according to the MVC design described in section 4. The classes were named as planned, and the dependency rules hold in the code. 
The Models do not refer to the Controller or the View. The Controller uses the `IParkereAPI` and `ICitySelector` interfaces.

"MockParkereAPI" was also implemented as planned. This allowed the UI to be developed even if the real backend was not ready. 

The layered structure from section 4.1 has held as well. 

For the Math library, the initial idea of estimation formulas and the general design plan was followed. This allowed for easier implementation during this phase. The Math library is a separate component. Its modules use shared Domain and Common types, and callers use `EstimationEngine` as the calculation entry point.

In addition there was unit testing created for the library.

### 7.2 Implementing features according to the plan

The current estimate flow uses city-specific parking and traffic adapters, backend orchestration through
`OccupancyEstimationService`, the Math modules, and in-memory estimate history. Helsinki uses its parking
WFS and City LAM traffic source; Tampere uses its parking WFS and Digitraffic traffic counts. The engine
normalizes traffic rates, applies sensor-to-area weights, carries eligible recent observations, advances
per-area state, and produces estimates. The UI presents an availability score and level, not a count of
free spaces. The service currently supplies an empty `BaselineTable`, so resident-profile adjustment is
not populated. Fintraffic facility reports follow a separate path and do not supply the street-area
baseline.

The UI was also implemented incrementally, in the order planned for the midterm submission. By the midterm, the OSM map, the data types, `IParkereAPI`, `MockParkereAPI`, `MapController`, the area, selection and status Models and most of the views were done, so the areas could be selected and the time changed using test data. After the midterm, the traffic layer (`TrafficStationListModel`, `MapLayersModel`), the parking facilities and the city selection were added, and the mock was replaced with the real backend. Because the Controller depends on `IParkereAPI` and `ICitySelector`, the MVC structure stayed the same. The additions included new Models and views, `ParkingAreaFilterModel` as a proxy, one new method in `IParkereAPI` (`parkingFacilities()`) and `ICitySelector`. The only planned UI feature that was not implemented is the daily occupancy chart.

### 7.3 Changes to the original design


- **City data sources.** Helsinki and Tampere use separate parking and traffic sources. The Tampere sensor catalog is restricted to its configured local area and should not be read as complete city-wide coverage. The traffic-light API is used by Python utilities, not by the application's current estimation path.
- **Backend structure.** The single `DataSource` interface (Strategy pattern) was split into several smaller port interfaces, one for each kind of data (section 4.1).
- **Weather data and daily chart.** Not implemented, because there was not enough time.
- **Occupancy estimate.** The estimate has not been validated as a reliable measure of actual occupancy. It is still shown as indicative, while the UI also presents source-provided area restrictions and schedules.
- **Filtering.** There is a separate `ParkingAreaFilterModel` proxy. It handles search, zone and payment-type filters over `ParkingAreaListModel`.
- **MockParkereAPI.** It only provided test data and was used to build the UI at the start. It is no longer used, because the UI now uses the real backend.

### 7.4 Known issues

- **Occupancy estimate.** The score has not been validated against ground-truth occupancy and is not a counted free-space total. Some complete time bins may have incomplete traffic observations.
- **Resident profile.** The application supplies an empty baseline table, so the resident-profile adjustment uses the zero-change fallback.
- **Changing the time.** If there is no estimate for the selected time, the latest estimate is shown.
- **No automatic update.** The data is updated only when the application starts, the city is changed or the user clicks refresh.
- **Permit.** Permit information is available only for Helsinki.
- **Filtering.** The zone filter has no live zone values. Payment-type filtering works for Tampere, whose source provides common payment restrictions; Helsinki does not provide them.
- **Helsinki area names.** The checked-in table is generated with WFS-style feature IDs, matching the key format used by the Helsinki source lookup. Whether every address label still describes the current source feature has not been independently verified.
- **Math configuration.** The relationship between `kMaxCarryForward` and `EngineConfig::dailyResetTime` is unverified.
