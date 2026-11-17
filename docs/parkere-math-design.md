# parkere math design

## 1. Goal and scope

Model measured traffic amounts onto the parking polygons of the map.

The math domain is a library component for calculations: value types in, value types out.

Parsing of data, presentation and other are not done by maths

### What the math will calculate
1. Normalisation of traffic flow data, to have simple values to estimate from
2. Per polygon accumulation, based on measurement point mapping against parking polygons
3. Resident baseline application, based on data gathered of work traffic
4. Estimates with variance


## 2. Sensor to polygon model

What each directed sensor provides: position (lon, lat), heading in degrees (station bearing, already resolved for the direction by the data provider), flow in vehicles per bin.

A vehicle that passes a sensor and heads towards a polygon is a possible arrival there. A vehicle heading away from a polygon that lies behind it is a possible departure from there.

```
for directed sensor k (position p_k, heading theta_k) and polygon j (centroid c_j):

  d_kj   = distance(p_k, c_j)
  phi_kj = bearing from p_k to c_j

  ahead_kj  = max(0,  cos(phi_kj - theta_k))            polygon lies in front of the vehicle
  behind_kj = max(0, -cos(phi_kj - theta_k))            polygon lies behind the vehicle

  rawA_kj = capacity_j * exp(-d_kj / L) * ahead_kj^m    arrival tendency
  rawD_kj = capacity_j * exp(-d_kj / L) * behind_kj^m   departure tendency

  aA_kj = rawA_kj / ( sum_j rawA_kj + E )               arrival weight
  aD_kj = rawD_kj / ( sum_j rawD_kj + E )               departure weight
```

E is the share of the flow that continues past the area (through traffic, far sensors). It makes far sensors contribute little, so no separate through traffic model is needed in the PoC.

Parameters (configuration): decay length L (start about 1000 m), alignment exponent m (start 2), elsewhere mass E.

Per polygon and bin:

```
arrivals_j(t)   = sum_k aA_kj * f_k(t)
departures_j(t) = sum_k aD_kj * f_k(t)
net_j(t)        = arrivals_j(t) - departures_j(t)
cumNet_j(t)     = cumNet_j(t-1) + net_j(t)           reset to 0 at the daily trough (about 04:00)
```

Limits: no road topology, weights are a heuristic. The mapper is an interface, so a road graph mapper can replace it without touching anything else.

## 3. Flow normalisation and bin length

Rates must become counts before they are summed:

```
count = rate (veh/h) * dt (hours)        example: 1344 veh/h over 5 min = 112 vehicles
```

The bin length is the integration step of the sum. It does not change the accumulated counting error much (that follows the total vehicles counted). It does change source cadence limits, travel lag alignment, output latency and how sharply peaks show. The `TimeBin` type carries its own length and nothing else depends on a fixed value.

Input must be fixed windows (`OHITUKSET_5MIN_KIINTEA_*`). Sliding windows overlap and would double count. The data provider is responsible for supplying only fixed windows.

For each flow in the mapper's weight tables, only `DataQuality::Ok` refreshes the injected last-good store. Faulty, missing, and previously imputed inputs carry the last good count for at most `maxCarryBins`, with its variance multiplied by `varianceInflation`; older flows are dropped. Per-polygon `imputedShare` is the sum of arrival and departure weights for carried or dropped flows divided by all expected-flow weights.

## 4. Baseline application

The resident part of the cumulative change is looked up per polygon, day type and time slot:

```
demand_j(t)   = cumNet_j(t) - residentChange_j(dayType, slot(t))
freeSpaces_j  = capacity_j - demand_j(t)
```

`residentChange` comes from the `BaselineTable`. Producing that table (typical profile, night plateau, regression) is a separate script task.

The profile is a level sampled at slot centers, not a per-bin increment. A profile slot width must be a whole multiple of the replay bin length. Linear interpolation is the default and wraps between Sunday and Monday; if either neighboring profile entry is absent, lookup falls back to the containing slot. `ProfileBaselineModel::hasEntry` distinguishes a missing entry (whose value remains zero) from a stored zero. Supply a day-type resolver when neighboring dates may be holidays.

## 5. Source folder structure

Everything is inside `src/`, separated into reusable domain types and the optional math component. Shared types such as `GeoPoint` and `ParkingPolygon` are not math-owned, so UI and other application components can depend on them without depending on estimation code. Math includes resolve from the math component's include root, for example `#include "stats/gaussian.hpp"`. Shared includes use `#include "domain/parking/parking_polygon.hpp"`.

```
src/
  CMakeLists.txt                   always adds domain; gates math with PARKERE_BUILD_MATH
  domain/
    CMakeLists.txt                 parkere_domain INTERFACE target
    geo/geo_point.hpp              parkere::geo::GeoPoint
    parking/
      facility_ref.hpp
      parking_polygon.hpp          parkere::parking::ParkingPolygon
  math/
    CMakeLists.txt                 parkere_math STATIC, C++20, links parkere_domain
    common/                        errors, results, and unit wrappers
    geo/                            geodesy operations on shared GeoPoint
    stats/                          Gaussian values and arithmetic
    timebase/                       bins, day types, and day slots
    traffic/                        traffic observations and normalization
    attribution/                    sensor-to-polygon mapping
    baseline/                       resident-change models
    estimation/                     state and per-polygon estimates
    engine/                         pure math orchestration
```

`parkere_domain` has no dependency on math. The optional `parkere_math` target depends on `parkere_domain`; consumers that only need shared types can link `parkere_domain` alone. Set `-DPARKERE_BUILD_MATH=OFF` to omit the math target.

Within the math component, module dependencies are one-way and acyclic:

```mermaid
flowchart BT
    common[common]
    geo[geo] --> common
    domainGeo[shared domain geo types]
    geo --> domainGeo
    traffic[traffic] --> stats
    traffic --> common
    traffic --> timebase
    traffic --> domainGeo
    domainParking[shared domain parking types]
    attribution[attribution] --> traffic
    attribution --> common
    attribution --> domainParking
    baseline[baseline] --> common
    baseline --> stats
    baseline --> timebase
    baseline --> domainParking
    estimation[estimation] --> stats
    estimation --> timebase
    engine[engine] --> attribution
    engine --> baseline
    engine --> estimation
    engine --> traffic
    engine --> common
    engine --> domainParking
    domain[parkere_domain]
    math[parkere_math] --> domain
```

## 6. Class diagram

The generated UML class diagram includes math types and their relationships,
including members. Generate it alongside the sequence diagram with the
[`math_uml` target](../README.md#math-uml-diagrams-and-api-docs); the Doxygen HTML
output also includes class documentation and call graphs.

The generated sequence diagram starts at `EstimationEngine::step` and follows one
time-bin estimation through normalization, flow resolution, per-polygon state and
baseline calculations, and result construction. It includes return types and
expressions where clang-uml can resolve them. The repository has no production
caller of the math library yet, so the external caller appears as the API boundary
rather than as a source-code participant. Mapper and model setup are separate paths.

```mermaid
classDiagram
    direction TB

    class TimeBin {
        <<value type>>
        +start
        +length
    }
    class GeoPoint {
        <<value type>>
        +lon
        +lat
    }
    class Gaussian {
        <<value type>>
        +mean
        +variance
        +add(other) Gaussian
        +subtract(other) Gaussian
        +scale(k) Gaussian
    }
    class DataQuality {
        <<enumeration>>
        Ok
        Imputed
        Faulty
        Missing
    }
    class DirectedSensor {
        <<value type>>
        +id
        +direction
        +position GeoPoint
        +headingDeg
    }
    class RawFlowObservation {
        <<value type>>
        +sensorId
        +direction
        +bin TimeBin
        +rate
        +quality DataQuality
    }
    class FlowObservation {
        <<value type>>
        +sensorId
        +direction
        +bin TimeBin
        +vehicles Gaussian
        +quality DataQuality
    }
    class FacilityRef {
        <<value type>>
        +name
        +capacity
    }
    class ParkingPolygon {
        <<value type>>
        +id
        +centroid GeoPoint
        +capacity
        +facilities FacilityRef list
    }
    class WeightEntry {
        <<value type>>
        +polygonIndex
        +weight
    }
    class SensorPolygonWeights {
        <<value type>>
        +arrivalsOf(sensor) WeightEntry list
        +departuresOf(sensor) WeightEntry list
        +expectedFlows() sensor-direction list
    }
    class ResidentChange {
        <<value type>>
        +polygonId
        +dayType
        +slot
        +change Gaussian
    }
    class BaselineTable {
        <<value type>>
        +find(polygonId, dayType, slot) ResidentChange
        +hasEntry(polygonId, dayType, slot) bool
    }
    class PolygonState {
        <<value type>>
        +polygonId
        +cumulativeNet Gaussian
    }
    class Provenance {
        <<value type>>
        +sensorsUsed
        +imputedShare
        +mapperName
    }
    class PolygonEstimate {
        <<value type>>
        +polygonId
        +bin TimeBin
        +arrivals Gaussian
        +departures Gaussian
        +cumulativeNet Gaussian
        +parkedDemand Gaussian
        +freeSpaces Gaussian
        +provenance Provenance
    }

    class IFlowNormalizer {
        <<interface>>
        +normalize(raw, bin) FlowObservation list
    }
    class ISensorPolygonMapper {
        <<interface>>
        +build(sensors, polygons) SensorPolygonWeights
    }
    class IBaselineModel {
        <<interface>>
        +residentChange(polygon, bin, dayType) Gaussian
    }
    class IStateEstimator {
        <<interface>>
        +advance(state, arrivals, departures) PolygonState
    }

    class RateToCountNormalizer
    class DirectionalKernelMapper
    class ProfileBaselineModel
    class AccumulatingEstimator

    IFlowNormalizer <|.. RateToCountNormalizer
    ISensorPolygonMapper <|.. DirectionalKernelMapper
    IBaselineModel <|.. ProfileBaselineModel
    IStateEstimator <|.. AccumulatingEstimator

    class DirectionalKernelConfig {
        <<value type>>
        +lengthScaleMeters
        +angularSharpness
        +maxRangeMeters
        +minRawWeight
        +capacityFloor
    }
    class EngineConfig {
        <<value type>>
        +binLength
        +dailyResetTime
    }
    class ImputationPolicy {
        <<value type>>
        +maxCarryBins
        +varianceInflation
    }
    class ILastGoodFlowStore {
        <<interface>>
        +lastGood(sensor, direction) FlowObservation
        +recordGood(observation)
    }
    class Interpolation {
        <<enum>>
        Step
        Linear
    }
    class StepInput {
        <<value type>>
        +bin TimeBin
        +dayType
        +flows RawFlowObservation list
    }
    class EngineState {
        <<value type>>
        +polygonStates PolygonState list
    }
    class StepResult {
        <<value type>>
        +state EngineState
        +estimates PolygonEstimate list
    }
    class EstimationEngine {
        <<service>>
        +step(input, state) StepResult
    }

    EstimationEngine --> IFlowNormalizer
    EstimationEngine --> IBaselineModel
    EstimationEngine --> IStateEstimator
    EstimationEngine --> SensorPolygonWeights
    EstimationEngine --> ParkingPolygon
    EstimationEngine --> EngineConfig
    EstimationEngine --> ImputationPolicy
    EstimationEngine --> ILastGoodFlowStore
    EstimationEngine ..> StepInput
    EstimationEngine ..> StepResult

    DirectionalKernelMapper --> DirectionalKernelConfig
    ProfileBaselineModel --> BaselineTable
    ProfileBaselineModel --> Interpolation

    DirectedSensor *-- GeoPoint
    ParkingPolygon *-- GeoPoint
    ParkingPolygon *-- FacilityRef
    RawFlowObservation *-- TimeBin
    RawFlowObservation *-- DataQuality
    FlowObservation *-- TimeBin
    FlowObservation *-- Gaussian
    FlowObservation *-- DataQuality
    SensorPolygonWeights *-- WeightEntry
    BaselineTable *-- ResidentChange
    PolygonState *-- Gaussian
    PolygonEstimate *-- Gaussian
    PolygonEstimate *-- Provenance
    EngineState *-- PolygonState
    StepResult *-- EngineState
    StepResult *-- PolygonEstimate
    StepInput *-- RawFlowObservation
```

Design notes:

- No ports. Everything the maths needs arrives as an argument (`StepInput`) or at construction (`SensorPolygonWeights`, polygons, `BaselineTable`). The library therefore has no idea where data comes from.
- The engine holds no hidden state. `step(input, state)` returns the new state and the estimates, so it is a pure function.
- `SensorPolygonWeights` is built once by the mapper from sensors and polygons, not per bin.
- Fixed PoC choices are the four concrete classes. Everything else is an interface, so a road graph mapper, a Kalman estimator or a delay model are additions, not edits.
- Every uncertain quantity is a `Gaussian`.

## 7. One step

```mermaid
sequenceDiagram
    participant C as Caller
    participant E as EstimationEngine
    participant N as IFlowNormalizer
    participant S as IStateEstimator
    participant B as IBaselineModel

    C->>E: step(input, state)
    E->>N: normalize(input.flows, input.bin)
    loop each polygon
        E->>E: arrivals, departures from weights
        E->>S: advance(state, arrivals, departures)
        E->>B: residentChange(polygon, bin, dayType)
        E->>E: parkedDemand and freeSpaces
    end
    E-->>C: StepResult (new state, estimates)
```

Daily reset: when the bin crosses `dailyResetTime`, `cumulativeNet` restarts from zero before the step is applied.

## 8. Future / TODO


- [x] Scaffolding in src
- [ ] Mapping of measurement points to parking polygons
- [ ] Mathematical modeling of vehicle rate conversion to parking estimates per polygon
- [ ] Refining the models and estimation structure, with baseline data, historics and other variables


### In the future
- [ ] Baseline parking spaces available per parking hall
    - [ ] Using that to estimate per parking hall
- [ ] More local database information on max traffic etc.
- [ ] Other
