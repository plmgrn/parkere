# Parkere – Design Document

COMP.SE.110 Software Design, 2026

Group: TAOP

Members: Pietari Vähäkuopus, Otto Palmgren, Tatu Paukkeri, Atte Toivanen

Version: Prototype 23.10.2026

---

### Table of Contents

|ID|Topic|
|---|---|
|1|Overview|
|2|Prototype|
|3|Use case and data sources|
|4|Technologies|
|5|Architecture & Design|
|6|Division of labour|
|7|AI usage|
|8|Self evaluation|

## 1. Overview

Parkere a map-based desktop application that helps a driver decide where to park in Tampere city centre. It shows the city's parking areas on a map and gives each area an occypancy estimate, for example "LIKELY FREE", "FILLIGN UP", "LIKELY FULL" for a chosen date and time. The estimate is calculated by combining the parking area data with traffic volumes from Digitraffic and, optionally, weather data from the Finnish Meteorological Institute FMI. 

No open real-time occupancy data exist for most street parking in Tampere, so the occupancy estimate is the value the application adds. It is derived from indirect signals (traffic towards the centre, time of day, weather) rather than read from single source. 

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

1. The user opens the application. The map shows the parking areas of Tampere city centre, coloured by the occupancy estimate for the current time. 
2. The user changes the date and time, for example to Saturday at 14:00. The occupancy estimates update. 
3. The user turns on the traffic layer to see the measurement stations and their current traffic volumes. 
4. The user clicks a parking area. The detail panel shows the area's information and a chart of the occupancy estimate over the day, next to the traffic volume and precipitation. 
5. The user filters the map, for example to show only areas in a certain payment zone, and picks a parking area. 

### 3.2 Data sources

| Data source | Data used | Format | Authentication | Notes |
|---|---|---|---|---|
| Tampere: paid parking areas in the city centre (City of Tampere, GeoServer WFS) | Parking area polygons and attributes | GeoJSON via WFS | None | Static data, last updated 2019. Native coordinates ETRS-GK24 (EPSG:3878). License CC BY 4.0 |
| Digitraffic road traffic, TMS (LAM) (Fintraffic) | Station locations; vehicle counts and average speeds per direction | JSON / GeoJSON; history as CSV | None (Digitraffic-User header recommended) | Real-time data plus daily raw CSV files for history |
| FMI open data (optional) | Temperature, precipitation; observations and forecast | XML (WFS) | None | Third data source if time allows |
| Tampere traffic-light API | Traffic / vehicle counts in traffic light junctions | JSON | None | Main source of data for pinpoint accuracy on traffic amounts. Some data values / points vary in what data is available. |

### 3.3 Combining the data

The data is linkey by location and time: 
* Location: each parking area is assigned the nearest TMS station on the main roads leading to the city centre. 
* Time: the user's selected date and time determines which traffic and weather values are used. 

The occupancy estimate is calculated as a score from 0 to 100, from three parts: 

1. Base profile by time: typical demand by weekday and hour. Higher on weekday working hours and saturday afternoons.
2. Traffic factor: traffic volume at the assigned stations. More traffic towards the centre than usual raises the estimate. 
3. Weather factor (optional): rain, snow or cold raises the estimate, since more people drie instead of walking or cycling. 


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

![Sequence diagram](../media/screenshots/sequence.png)

### 5.3 Class diagrams

#### 5.3.1 Class diagram of the UI

![UI class diagram](../media/screenshots/ui_class_diagram.png)

`MapController` is the only class in the UI that uses the backend, and it uses it only through the `IParkereAPI` and `ICitySelector` interfaces. It handles the user actions coming from QML and updates the six Models. The Models do not know about the Controller or the backend. They only hold data and state, and QML binds to their properties and signals. `MockParkereAPI` implements `IParkereAPI` with generated test data, so the UI could be developed before the real backend was ready. `IParkereAPI` notifies its listeners with a `DataStatus` value when a data update finishes (Observer pattern). The diagram shows only the public methods that matter for the architecture.

#### 5.3.2 Class diagram of Math library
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


### 5.4 Information flow of the software
The software uses API components to retrieve data from APIs which is then utilized along with database information to form calculations for the parking space availability estimates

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
    Estimates --> BackendAPI[Parkere API]
    BackendAPI --> UI[Map and parking UI]
```

### 5.5 Components and responsibilities

* UI Components
    * Responsible for the UI creation and handling
* Math library
    * Handle the data gathered from APIs
    * Process the data<->parkingpolygon relation
    * Calculate the estimation for parking space availability

### 5.6 Internal structure of the components

Internal structure of components is still under work.

### 5.7 Third-party libraries and where they are used

No third party libraries were used for this part.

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
OSM is great choice for this project since it is free, and there is no API-key needed. OSM works great with Qt. MapPolygon is good to have and it works perfectly to picture the parking area. 
The map is centered to the city center of Tampere when the application is opened. 
#### 5.8.4 Interface between UI and backend: IParkereAPI and a mock implementation
The UI depends on the interface, not concretely on the backend. 
Mock produces test-data of 8 different areas. 
Mock can be used to simulate latency and errors, this allows the download and error statuses to be tested. 
The implication is decided only in the main.cpp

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

### 6.3 Contributions by the midterm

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
| OSM map of Tampere city centre | Done |
| Data types, `IParkereAPI` and `MockParkereAPI` | Done |
| `ParkingAreaListModel` and parking areas as polygons on the map | Done |
| `SelectionModel`, `MapController` and `AreaDetailsPanel` | Done |
| `StatusModel` and `StatusBanner` | Model done, banner missing |
| `ControlBar` and changing the date and time | Done (but date picker currently not working) |
| Filtering, traffic layer and occupancy chart | Designed, not started |
| Math library | Initial logic and wiring done. Improvement and using actual API data missing |

### 8.1 Sticking to the original design
The UI was implemented according to the MVC design described in section 5. The calsses were names as planned, and the dependency rules hold in the code. 
The model does not refer to the Controller or the View, and the Controller only knows the "ParkereAPI" interface. 

"MockParkereAPI" was also implemented as planned. This allowed the UI to be developed even if the real backend was not ready. 

The layered structure from section 5.1 has held as well. 

For the math library, the initial idea of estimation formulas and the general design plan was followed. This allowed for easier implementation during this phase. The math library is a separate component, being usable as-is. The library has some shared classes that are used. And the flow of data out of the library is from a single point, providing easy usage for callers.

Also a test script was created in `main.cpp` to demo the functionality of the math library and to demonstrate the calling syntax.

In addition there was unit testing created for the library.

### 8.2 Implementing features according to the plan

For the math library the feature implementation has proceeded incrementally, starting from basic formulations and classes to creating more of the necessary logic components and formulas needed for the estimations.

### 8.3 Anticipated changes for the remaining features

The traffic light API is currently not providing data, with a return code of 200, but without any data from the measurement points. If this is still the case in the future, a new solution is going to be necessary.

For the math library, there might be changes to come depending on multiple factors. Different factors include, status of APIs, possibilites of using a database, along with any observed issues with the estimations when using real data.

## 9. Open questions and next steps

* What to do if traffic light API doesn't work (crucial data source)
* Unifying of the components and streamlining operation
* Getting the software running as a true single unit
<!-- Decisions still open, risks, questions for the TA meeting. -->
