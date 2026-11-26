# Parkere components

The source tree separates the UI, backend integration, reusable contracts and domain types,
optional calculations, and third-party headers.

## Components

- `parkere_contract` (`contract/`): Qt-free API interfaces and DTOs shared by the Controller and backend.
- `parkere_domain` (`domain/`): header-only, reusable value types such as `parkere::geo::GeoPoint`, `parkere::parking::ParkingPolygon`, and `parkere::parking::ParkingAreaData`. `ParkingPolygon` contains geometry and math inputs; `ParkingAreaData` owns the area's name and source metadata alongside that polygon. The UI-facing `ParkingArea` composes `ParkingAreaData` with payment-zone fields, so the name and source metadata have one shared owner. These types do not depend on UI, backend, or math implementations.
- `parkere_common` (`common/`): standard-library error, result, and unit types shared by math and backend.
- `parkere_math` (`math/`): optional C++20 static library for geodesy calculations and parking-demand estimation. It depends on `parkere_domain` and the C++ standard library.
- `parkere_backend` (`backend/`): internal application, history, port, adapter, and API implementation. Its implementation include path is private to the target.
- `parkere_http` (`http/`): HTTP helpers linked with OpenSSL and zlib.
- `parkere_vendor_headers` (`third_party/`): bundled cpp-httplib and nlohmann/json headers.

The View depends on the Controller and Models. The Controller uses the shared contract and Models;
backend implementations depend on the contract, ports, domain/common types, and math. `main.cpp`
is the composition root that wires concrete backend implementations into the UI.

Build math by default with `cmake -S . -B build` and `cmake --build build`. Set `-DPARKERE_BUILD_MATH=OFF` to configure the application without building the math component. The domain and contract targets remain available in either configuration.

## Math module dependencies

Math modules may include only declared dependencies and must not form cycles:

- `geo` -> `common` and shared domain `geo`.
- `stats` and `timebase` have no module dependencies.
- `traffic` -> `stats`, `timebase`, `common`, and shared domain `geo`.
- `attribution` -> `traffic`, `common`, and shared domain `parking`.
- `baseline` -> `stats`, `timebase`, `common`, and shared domain `parking`.
- `estimation` -> `stats` and `timebase`.
- `engine` -> `attribution`, `baseline`, `estimation`, `traffic`, `stats`, `timebase`, `common`, and shared domain `parking`.

`parkere_math` links `parkere_domain` publicly so its shared types and include paths are available to consumers. The domain target has no dependency on math.

`EngineConfig::binLength` is the configured cadence; each `TimeBin::length` is the actual input interval. The engine validates that they agree rather than redefining a single value.

## Adding a strategy

Add a class implementing the relevant math interface in that module. Add its source to the module's `CMakeLists.txt` if needed and inject it through the interface; shared domain types should remain independent of math strategies.

## Time basis and estimate bounds

`TimeBin` uses `std::chrono::sys_seconds` and has no timezone. Slot calculation and the daily reset use the timestamp's day boundary; callers must provide bins in the intended local-time basis if local profiles and reset times are required. The scaffold keeps `freeSpaces` as an unclamped Gaussian, matching the design's open question.
