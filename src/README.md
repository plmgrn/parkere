# Parkere components

The source tree separates the UI, backend integration, reusable contracts and domain types,
required calculations, and third-party headers.

## Components

- `parkere_contract` (`contract/`): Qt-free API interfaces and DTOs shared by the Controller and backend.
- `parkere_domain` (`domain/`): header-only, reusable value types such as `parkere::geo::GeoPoint`, `parkere::parking::ParkingPolygon`, and `parkere::parking::ParkingAreaData`. `ParkingPolygon` contains geometry and math inputs; `ParkingAreaData` owns the area's name and source metadata alongside that polygon. The UI-facing `ParkingArea` composes `ParkingAreaData` with payment-zone fields, so the name and source metadata have one shared owner. These types do not depend on UI, backend, or math implementations.
- `parkere_common` (`common/`): standard-library error, result, and unit types shared by math and backend.
- `parkere_math` (`math/`): required C++20 aggregate target for geodesy calculations and parking-demand estimation. Its submodules have separate targets and depend on `parkere_domain` and `parkere_common`.
- `parkere_backend` (`backend/`): aggregate target for separate API, application, history, ports, and adapter targets. Backend headers use the backend include root; shared common, domain, contract, and math targets expose their own roots.
- `parkere_http` (`http/`): HTTP helpers linked with OpenSSL and zlib.
- `parkere_vendor_headers` (`third_party/`): bundled cpp-httplib and nlohmann/json headers.

The View depends on the Controller and Models. The Controller uses the shared contract and Models;
backend implementations depend on the contract, ports, domain/common types, and math. `main.cpp`
is the composition root that wires concrete backend implementations into the UI.

Configure and build with `cmake --preset basic-release` and `cmake --build --preset basic-release`. Math is required by the backend and is always part of the application build. Project targets use the shared warning policy defined by `parkere_build_options`.

## Math module dependencies

Math modules may include only declared dependencies and must not form cycles:

- `geo` -> `common` and shared domain `geo`.
- `stats` has no module dependencies; `timebase` depends on the shared traffic time-bin type in `parkere_domain`.
- `traffic` -> `stats`, `timebase`, `common`, and shared domain `geo`.
- `attribution` -> `traffic`, `common`, and shared domain `parking`.
- `baseline` -> `stats`, `timebase`, `common`, and shared domain `parking`.
- `estimation` -> `stats` and `timebase`.
- `engine` -> `attribution`, `baseline`, `estimation`, `traffic`, `stats`, `timebase`, `common`, and shared domain `parking`.

`parkere_math` aggregates the module targets and links `parkere_domain` and `parkere_common`. The domain target depends on common value types, not on math.

`EngineConfig::binLength` is the configured cadence; each `TimeBin::length` is the actual input interval. The engine validates that they agree rather than redefining a single value.

## Adding a strategy

Add a class implementing the relevant math interface in that module. Add its source to the module's `CMakeLists.txt` if needed and inject it through the interface; shared domain types should remain independent of math strategies.

## Time basis and estimate bounds

`TimeBin` uses `std::chrono::sys_seconds` and has no timezone. Slot calculation and the daily reset use the timestamp's day boundary; callers must provide bins in the intended local-time basis if local profiles and reset times are required. The scaffold keeps `freeSpaces` as an unclamped Gaussian, matching the design's open question.
