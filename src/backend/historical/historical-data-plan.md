
## Historical estimates: implementation status

Status as of 24 November 2026. The goal is to show estimates for a selected
date and time on the existing map and area details, while preserving live
updates. The implementation is **not yet connected to the UI**: selecting a
2024 date does not currently produce a CSV-backed map estimate.

### Implemented

- The application composition provides a lazy Helsinki CSV source to the
  estimation service. It reads `data/hki_liikennemaarat.csv` relative to the
  working directory when queried. The inspection executable is no longer built.
- The [historical traffic interface](backend/historical/historical_traffic_source.hpp)
  currently represents traffic profiles, not persisted exact observations.
  The CSV importer retains source, year, interval and optional direction,
  converts documented hourly and 15-minute counts to hourly rates, and indexes
  lookups by time. Same-year lookup and opt-in nearest-year lookup are supported.
- [Historical bin adaptation](backend/historical/historical_traffic_bin.cpp)
  resolves source-local time, checks interval coverage and retains source
  details. It only creates directed engine inputs when separately supplied
  metadata matches the source, station, direction and source year; missing
  metadata is reported, not invented.
- The engine accepts profile-derived flows separately from measured flows and
  does not record profiles as fresh last-good observations. Projection retains
  the profile share.
- [HistoricalEstimator](backend/historical/historical_estimator.cpp) combines
  the existing mapper, day-context provider, isolated replay and projector.
  Replay uses its own engine and state, starting from the configured daily
  reset with the current zero-state and empty-baseline behaviour. Its result
  retains source years and limitations, and leaves areas without attributed
  inputs unavailable. The application does not yet invoke this calculation.
- The API no longer substitutes the latest live snapshot for a missing
  selection older than the current hour; current-hour and future fallback
  remain available.

### Still needed

1. Convert CSV coordinates from EPSG:3879 to WGS84 and verify the conversion
   against known points. No projection library or converter has been added.
2. Resolve road headings from reliable metadata, or establish a justified
   alternative attribution method. The CSV describes direction 1 as towards
   the city centre, except D1-D13 where it is west; it does not provide exact
   per-road heading angles. Unknown directions must remain distinguishable.
3. Connect historical calculations asynchronously to the existing Controller,
   models, map and details, discard stale results, and show approximation and
   coverage limitations. The date picker and 365-day Controller limit still
   prevent the planned historical selection workflow.
4. Extend the storage contract for exact observations and their precedence over
   profiles. Add live startup and gap recovery, including compatible,
   persistent checkpoints and last-good-flow state.
5. Resolve the intended daily-reset time, time zone and carry-forward policy.
   Currently `main.cpp` passes `kMaxCarryForward` as the engine's daily-reset
   setting; historical replay uses that configured reset in the UTC bin basis.
   Do not silently change live semantics.
6. Verify real CSV-backed map output, live recovery, cross-year fallback and
   historical/live state isolation end to end. Present-day parking topology and
   capacity may not match the selected historical date.

The Helsinki CSV describes a representative Monday-to-Thursday autumn day,
not observations from the selected date. See the
[source documentation](https://hri.fi/data/fi/dataset/liikennemaarat-helsingissa/resource/a652b375-548a-4ebe-a396-18500595244f).

### Last verification

The application built with Qt 6.12.0 MinGW and 27 focused backend and engine
tests passed. The real CSV lookup returned 114 same-year profiles for 2024 at
14:00; engine integration tests used fixture metadata, not resolved real-world
headings. The live Helsinki traffic-source test file is currently disabled.
The full test suite and interactive historical map behaviour were not verified.