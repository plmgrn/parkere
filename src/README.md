# Parkere components

The source tree separates reusable application-domain types from optional calculations. Neither component depends on third-party libraries.

## Components

- `parkere_domain` (`domain/`): header-only, reusable value types such as `parkere::geo::GeoPoint` and `parkere::parking::ParkingPolygon`. `ParkingArea` composes that same `ParkingPolygon` for its identity, capacity, centroid, and boundary; UI metadata stays on `ParkingArea`. UI, map, and other application components can use these types without depending on the math library.
- `parkere_math` (`math/`): optional C++20 static library for geodesy calculations and parking-demand estimation. It depends on `parkere_domain` and the C++ standard library.

Build math by default with `cmake -S . -B build` and `cmake --build build`. Set `-DPARKERE_BUILD_MATH=OFF` to configure the application without building the math component. The domain target remains available in either configuration.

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
