# Parkere – Design Document

COMP.SE.110 Software Design, 2026
Group: TAOP
Members: Pietari Vähäkuopus, Otto Palmgren, Tatu Paukkeri, Atte Toivanen
Version: Prototype 23.10.2026

---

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
| Core language | C++ | C++17/20 | |
| Build system | CMake | | |
| UI framework | | | |
| HTTP / JSON | | | |
| Visualization | | | |
| Unit testing | | | |
| Version control | Git, GitHub | | |
| AI tools | | | See section 7 |

## 5. Architecture

### 5.1 Main components

At the high level, the application is designed in a layered manner. The backend of the application is responsible for fetching and processing data from third-party APIs. The frontend is built on top of the backend and provides the UI for the application. A proxy may be added if the frontend can not or should not directly use the interface provided by ParkereAPI.

![Component diagram](../media/screenshots/structure.png)

The backend of the application is designed to allow for additional data or external APIs to be easily added. To implement its API, the backend uses multiple DataSources. The DataSource interface is an implementation of the strategy pattern, and so allows for concrete DataSources to be used interchangeably. A concrete DataSource class fetches data from the external APIs and converts it to a format internal to the backend. The ParkereAPI class acts as a facade for the DataSources.

### 5.2 Interaction example

An interaction where the user sets the date and time in the user interface, which results in the occupancy estimates updating.

![Sequence diagram](../media/screenshots/sequence.png)


### 5.3 Math library overview diagrams

These diagrams cover the math library of parkere software, where data is handled and processed into a format that is usable in other parts of the software. The diagrams are an overview of the math library. For excessive information and more indepth look diagrams, there is a configuration installed for creating automatic documentation with doxygen and clang-uml, along with mermaid formatted output for markdown document type support.

#### Architecture (overview)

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

#### Math class relationships (overview)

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

#### Math-library estimation sequence (overview)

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

The project-level architecture is layered: external traffic and parking data enter
through backend data sources, are converted to domain values, and feed the math
library; estimates are then exposed to the UI.

## 6. Division of labour

### 6.1 Prototype and initial design

| Member | Prototype and initial design |
|---|---|
| Tatu Paukkeri | Figma prototype: views, transitions between them |
| Atte Toivanen | Design document: chapters 1 - 6 |
| Pietari Vähäkuopus | Design document: chapter 5 |
| Otto Palmgren | GitHub repository setup, API testing, design document section 3.4 |

### 6.2 Responsibilities going forward

| Member | Components / subsystems |
|---|---|
| [Name 1] | |
| [Name 2] | |
| [Name 3] | |
| [Name 4] | |

## 7. Use of AI tools


| Member | Tool | Used for | How the output was used |
|---|---|---|---|
| Atte Toivanen | Claude (Anthropic) | Markdown template for this document; drafting the design document from the group's topic and data sources; checking API documentation (formats, endpoints, authentication) | Reviewed, edited and completed by the group |
| Tatu Paukkeri | Figma agent, Figma Make | Drafting the first design of the application from the group's topic and data sources; creating the prototype from the design and design document | Reviewed and edited by the group |
| Pietari Vähäkuopus | [tool / none] | | |
| Otto Palmgren | Claude, GitHub copilot (Automatic model selection) | Claude for some templating / planning API sources. Copilot for helping with demo script generation, along with default inline coding help tools | In python scripts that were used for API testing |

<!-- Be specific: which parts were AI-assisted, what prompts were used in general terms, and what you changed. Keep logs/prompts available in case the TA asks. -->

## 8. Open questions and next steps

<!-- Decisions still open, risks, questions for the TA meeting. -->
