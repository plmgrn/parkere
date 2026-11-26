## Numerical traffic/parking estimation for polygons

This module stores cumulative polygon state, provenance, and complete
per-bin estimation results. A state estimator advances one polygon's
cumulative net flow from its aggregated arrivals and departures.

`AccumulatingEstimator` adds arrivals and subtracts departures. The
estimation engine owns the caller-visible state and produces
`PolygonEstimate` values for each bin.