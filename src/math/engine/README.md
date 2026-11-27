# Estimation engine

`EstimationEngine` coordinates the math modules for one fixed time bin. It
normalizes acceptable traffic rates, carries forward recent good observations
for faulty or missing flows, attributes flow counts to parking polygons, and
combines those counts with baseline and cumulative-state estimates.

The caller supplies each `StepInput` and the previous `EngineState`. A
successful `step()` returns the next state and one `PolygonEstimate` per
configured polygon. The caller retains the returned state between steps.
`EngineConfig` defines the bin cadence and daily reset time;
`ImputationPolicy` controls carry age and variance inflation. The in-memory
last-good-flow store is injected into the engine and is safe for concurrent
access.