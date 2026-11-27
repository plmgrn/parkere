# TODO

Compiled from TODO comments and unchecked project checklists on 2026-11-27. These items reflect what the source files record; their current implementation status has not been rechecked.

## Data sources and backend

- [ ] Find an API source for parking spaces marked P on the map, which may be privately owned. ([README.md](README.md#project-status-and-todo))
- [ ] Verify that API sources provide correct, up-to-date parking-space locations. ([README.md](README.md#project-status-and-todo))
- [ ] Integrate a weather source; precipitation is currently always zero. ([README.md](README.md#project-status-and-todo), [parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Account for maximum parking duration in ParkingDisc areas when that information is available. ([parkere_api.cpp](src/backend/api/parkere_api.cpp))
- [ ] Map parking halls to their capacities. ([facility_ref.hpp](src/domain/parking/facility_ref.hpp))

## UI and estimation

- [ ] Move facility occupancy classification from the View into the math module. ([ParkingMap.qml](src/view/ParkingMap.qml))
- [ ] Map measurement points to parking polygons. ([parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Model conversion of vehicle rates into per-polygon parking estimates. ([parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Refine the estimation models using baseline, historical, and other data. ([parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Determine baseline available spaces per parking hall and use it to estimate occupancy per hall. ([parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Add more local database information, such as maximum traffic. ([parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Clarify the unspecified “Other” item in the math design TODO list. ([parkere-math-design.md](docs/parkere-math-design.md#8-future--todo))
- [ ] Revisit and expand math TODOs when the traffic-light API is available again. ([src/math/README.md](src/math/README.md))

## Infrastructure and cleanup

- [ ] Decide whether to add more HTTP client configuration parameters. ([http_utility.hpp](src/http/http_utility.hpp))
- [ ] Decide whether the math component should be packaged as a DLL or created as an object by a higher-level caller. ([src/math/README.md](src/math/README.md))
- [ ] Define project-wide settings and configurations that should work across environments. ([.gitignore](.gitignore))
