## Estimation engine

The engine is the math library's per-bin coordinator. It does not fetch data or decide where sensors belong; callers give it one `StepInput`, the previous `EngineState`, and the engine returns the next state plus one estimate per polygon.

## What it does today

For each step, the engine:

1. Converts valid flow rates to vehicle counts for the bin. The normalizer currently models count variance as Poisson variance.
2. Splits each directed flow into polygon arrivals and departures using the configured weights.
3. Uses good readings and historical profile readings directly. Faulty or missing readings can reuse the last good value for a limited number of bins, with inflated variance; after that they contribute zero.
4. Advances cumulative net flow, applies the configured daily reset, and subtracts the baseline model's resident change to produce parked demand and free spaces.
5. Returns provenance shares for measured, profile, and imputed/dropped inputs.

The core is dependency-injected and deterministic for fixed inputs. Tests cover weighted flow splitting, good/profile/faulty/missing inputs, carry-forward limits, and invalid policy values. The test suite checks the implementation's math and edge handling; it does not establish that the estimates match real parking occupancy.

## Current status and correctness notes

- **This is a net-flow model, not an occupancy counter.** `EngineState::zeroFor()` starts cumulative net flow at zero. Without a starting occupancy value, cumulative arrivals minus departures cannot tell how many vehicles were already parked when estimation began.
- **The default baseline is empty.** The default engine factory currently supplies no baseline entries, so missing resident-change values resolve to zero. The engine supports profile inputs and a baseline model, but those features need real, validated data to improve an estimate.
- **Every step needs a complete, ordered time series.** `step()` checks the bin length and polygon-state order, but it has no timestamp in `EngineState` to detect skipped or repeated bins. The caller must provide contiguous bins. If bins are skipped, cumulative flow is lost; callers should catch up or explicitly mark/reset the estimate as unreliable.
- **Carry-forward is intentionally simple.** A stale last-good count is reused in each eligible bin and its variance is inflated. This can be wrong when traffic changes quickly, so the carry policy needs calibration against actual sensor behavior.
- **Weights are an assumption, not a measured parking relationship.** Distance, direction, and capacity weights distribute road counts among polygons. The engine does not know whether a vehicle passing a sensor actually entered or left a parking area.
- **Reported variance is incomplete uncertainty.** It reflects the count model and carry-forward inflation, not uncertainty in the weights, initial occupancy, or whether the flow is parking-related.

## TODO

1. **Define the starting occupancy.** Add a reliable initial occupancy/anchor or a validated warm-up/replay strategy. Until then, expose the result as net-flow change (or unknown), rather than implying it is absolute occupancy.
2. **Make time continuity explicit.** Have the caller process every bin in order, or detect gaps and mark/reset the resulting state. Add tests for skipped bins, repeated bins, and restart behavior.
3. **Wire and validate a real baseline/profile.** Define what the baseline represents, load it in the runtime path, and test that its units and time basis match the engine.
4. **Calibrate imputation.** Measure how often last-good carry-forward helps or hurts; consider how the mean should decay/change as a reading gets older, not only how its variance grows.
5. **Validate the mapping and model against independent occupancy observations.** Tune or reject the flow-to-polygon assumptions using measured outcomes, and include model/mapping uncertainty in confidence.
6. **Test reset boundaries and clock semantics.** Add coverage for a reset at a bin boundary, a bin spanning reset time, and the intended time zone/DST behavior.
