## Domain

The domain contains Qt-free value types shared by the UI, backend, and math
components.

- `geo::GeoPoint` stores longitude and latitude in degrees.
- `parking::ParkingPolygon` stores a parking area's identity, geometry, capacity,
  and associated facilities. It contains only data used by geometry and
  estimation code.
- `parking::ParkingAreaData` combines a polygon with its display name,
  restrictions, and city-specific parking information. Keep this metadata here
  rather than on `ParkingPolygon`; the UI-facing `ParkingArea` composes this
  value with payment-zone fields.
- `parking::ParkingFacilityData` stores shared facility identity, location, and
  the latest availability report. The backend source and UI API use this
  Qt-free value; the contract layer provides its `ParkingFacility` name as an
  alias.
- `traffic::DirectedSensor`, `traffic::RawFlowObservation`,
  `traffic::DataQuality`, and `traffic::TimeBin` define shared traffic source
  values. Math namespace aliases preserve existing math call sites.