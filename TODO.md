# TODO

## Data sources and backend

- [ ] Find a source for public on-street parking spaces not represented by the current area polygons.
      Fintraffic facility markers are separate and already appear on the map.
- [ ] Verify that the source parking locations and attributes remain accurate and current.
- [ ] Integrate a weather source; precipitation is currently zero.
- [ ] Account for maximum parking duration in ParkingDisc areas when that information is available.
      ([parkere_api.cpp](src/backend/api/parkere_api.cpp))
- [ ] Map parking halls to their capacities where the source data supports it.
      ([facility_ref.hpp](src/domain/parking/facility_ref.hpp))

## UI and estimation

- [ ] Populate and validate resident-profile baseline data; the service currently supplies an empty
      baseline table. ([occupancy_estimation_service.cpp](src/backend/app/occupancy_estimation_service.cpp))
- [ ] Assess estimate reliability against ground-truth occupancy and improve the model when suitable
      historical or local data is available.
- [ ] Decide whether facility occupancy classification should move from the shared Common policy into
      Math. Classification is currently implemented in
      [facility_occupancy_policy.hpp](src/common/facility_occupancy_policy.hpp); it is not an unfinished
      View calculation.

## Infrastructure

- [ ] Decide whether additional HTTP client configuration is needed.
      ([http_utility.hpp](src/http/http_utility.hpp))
