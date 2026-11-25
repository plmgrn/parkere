# Parkere: estimator rework plan

This covers Tampere and Helsinki. The goal is to address estimates that appear close to 0% fill. The estimator accumulates net traffic changes across bins, but the sensors see only part of the traffic and the model has no initial occupancy or parking-stay model.

No testing in this doc. Formulas and engine get their own QA later. What we do now is check every number, unit and formula by reading the source docs and doing the math by hand, so we know what we are building on.

## Where we are

Data is thin and some of it is bad. Traffic readings are distributed among parking polygons using distance, direction and capacity. Two separate problems are tangled together here: the input is poor, and the model has no explicit memory of how long cars stay parked.

The second one is the main issue, so most of this doc is about it.

## Why it sits at 0%

These are suspects, not proven facts. Each one should be confirmed by following a few real numbers through the code by hand.

- Departures are built from the same counts as arrivals, just with the heading flipped, and both weight tables are normalized. For a sensor with nonzero weights on both sides, the total net mean over all polygons is zero for that bin. If one side has no weights, this cancellation does not necessarily hold. This is a net-flow model, not an occupancy stock.
- The cumulative value resets to 0 at 04:00 UTC and the default baseline table is empty. The real city is not empty at that time, residents are parked all over it.
- Negative values get clamped to 0 for display. How many polygons are negative, and the typical size of positive values, still needs a measured sample.
- The sensors only see a slice of the traffic. In the Tampere check only one TMS station is inside the box, the others are 0.5 to 4.4 km away on state roads (vt12, vt9, vt3, kt65). Street traffic in the centre is not measured at all. Even perfect math on what we see gives a tiny pile compared to the thousands of cars that really sit in the centre at noon.

So the fix is not tuning the kernel. The model needs a stock that remembers, a level that does not depend on a few sensors, and a way to correct itself.

## High priority: timestamps, staleness and future estimates

Every traffic value and estimate must retain the time it actually describes throughout intake, normalization, attribution, state updates, persistence and output. A timestamp for when a value was fetched or displayed is not a substitute for its measurement time. This is a prerequisite for both parking-stay decay and reliable handling of stale data.

Current behavior is not a future forecast: [the API](../backend/api/parkere_api.cpp) first looks for a snapshot at the requested time and, if none exists for the current hour or later, returns the latest snapshot. Its score is reused unchanged even hours or days into the future. The API's confidence is based on the snapshot's age relative to now, not on the requested forecast horizon. A snapshot timestamp does not prove that all of its contributing traffic was fresh. The UI can request times up to 30 days ahead, but selecting a future time does not advance the engine or predict traffic.

Required time information and behavior:

- Keep each observation's source, sensor and direction, measurement window start and end, source measurement time when supplied, fetch time and quality. Preserve the original source time for carried or imputed values instead of making them look newly measured; mark profiles and forecasts as such, not as measured observations.
- Timestamp each state with the instant it represents. Timestamp each output with its target time, the state or observation times used to produce it, its generation time, and whether it is an observation-based estimate or a forecast. Preserve enough per-input provenance, or an explicitly defined summary of input ages and quality, to assess mixed fresh and stale inputs.
- Compute observation freshness from the original measurement time or window, using a defined source-specific rule and threshold. Handle stale, missing, faulty and carried inputs explicitly; do not silently make them fresh or treat missing data as zero traffic. Decide how stale input affects uncertainty, confidence and whether an estimate is available.
- Apply stay decay using elapsed time since the estimated parking arrival, or a mathematically equivalent timestamped group state. This is separate from sensor freshness: an old traffic reading may be stale as a measurement but its estimated parking arrivals can still contribute to the stock according to their stay distribution.
- Process each time window at most once and in time order. Define how to handle gaps, duplicates, out-of-order or corrected readings, and resets or restarts spanning a gap. Persist the state time and enough information to resume or replay without double counting; report when missing history prevents a trustworthy result.
- For a future target, advance from a known timestamped state, use explicitly identified future traffic inputs, and account for the forecast horizon and uncertainty. If a valid forecast cannot be produced, return unknown or clearly label a last-known value as such rather than presenting it as a prediction.
- Store instants in UTC, retain source offsets where needed, and convert to local time for schedules and day types with an explicit daylight-saving rule. Define the meaning of bin boundaries and avoid comparing an observation from a later time to an earlier estimate.

Current gaps: [raw flow observations](traffic/raw_flow_observation.hpp) retain the bin but not the original measurement or fetch time; carried values are assigned the new bin in [the engine](engine/estimation_engine.cpp). [Engine state](engine/engine_state.hpp) has no state timestamp. [Snapshots](../backend/history/occupancy_snapshot.hpp) have a bin but do not preserve per-input measurement times, and the UI estimate has a requested time and one source time, not complete input provenance. Decide any changes to the shared UI/backend interface with the group before implementation.

## The main idea: occupancy is a stock

Occupancy now is everything that arrived earlier and has not left yet. Some cars that arrived at 08:00 may still be there at 15:00. The current bin only adds to a stock that was built over earlier hours.

Write it down per polygon (or per group of polygons, still to decide):

```
arrivals(t)   = cars that start parking during bin t
O(t)          = cars parked at the end of bin t
S(d)          = chance a car that arrived d minutes ago is still there

O(t) = sum over all earlier bins s of  arrivals(s) * S(t - s)  +  leftover(t)
```

leftover is whatever was already parked before we started counting (overnight cars), and it also drains over time.

Summing over all past bins is heavy and needs long history. A cheap version is to mix a few exponential decays and keep one number per decay per polygon:

```
O_k(t) = O_k(t-1) * exp(-dt / tau_k)  +  w_k * arrivals(t)
O(t)   = sum over k of O_k(t)

w_k sum to 1, tau_k = typical stay length of group k
```

Example groups: a short stay of under an hour, a few hours, a workday, and an overnight group. The numbers for tau and w are placeholders until we find a real source for them (parking surveys from the cities are the first place to look). One known weakness: an exponential is memoryless, but workday cars really leave at 16 to 18, not at random. A fixed leave-time mix may fit better. Decide after we see the data.

What this changes: departures no longer come from mirrored outbound traffic. They come from the cars that were already parked, using stay length. Arrivals at 08:00 contribute to the expected stock at 15:00 in proportion to their chance of still being parked.

The state has to survive. Do not reset to 0 at 04:00. If we want a daily re-anchor, reset to the prior value for 04:00 local time, and keep state on disk so a restart does not drop everything back to empty.

### What the current code remembers

The current engine carries each polygon's cumulative net arrivals minus departures from one processed bin to the next. An earlier reading can therefore still affect a later estimate until later flows offset it or a processed bin crosses the daily reset. It is not tracked as individual parked cars, does not decay with age, and has no stay-duration probability. The reset clears the state before applying the entire reset-crossing bin. See [the accumulator](estimation/accumulating_estimator.cpp) and [engine](engine/estimation_engine.cpp).

The live service initializes that state to zero, keeps it in memory, and processes only the latest complete bin on each update; missed bins are not replayed. Selecting a time in the UI does not run later engine steps. For a future time with no matching snapshot, the API returns the latest snapshot, not a forecast of departures or future arrivals. The separate historical replay feeds consecutive historical profile bins through the same accumulator; it is not the UI future-forecast path. See [the service](../backend/app/occupancy_estimation_service.cpp), [API](../backend/api/parkere_api.cpp), and [historical replay](../backend/historical/historical_replay.cpp).

### Stay probability and future estimates

The survival function above is the proposed way to represent the question "of the cars that started parking, how many are still parked later?" For illustration only, if 100 cars started parking at 08:00 and S(15 minutes) = 0.95 and S(5 hours) = 0.20, their expected remaining contribution would be 95 at 08:15 and 20 at 13:00. These probabilities are examples, not measured values. Traffic passing a sensor is not the same as parking arrivals: first estimate what fraction actually parks in the relevant area, without counting the same vehicle at multiple sensors.

The exponential groups implement S(d) = sum_k w_k * exp(-d / tau_k). With nonnegative weights summing to one, even a mixture cannot exactly reproduce both example probabilities: S(15 minutes) = 0.95 implies S(5 hours) >= 0.95^20, or about 0.36. Use another survival curve if measured data supports that shape. A survival curve must start at 1, stay between 0 and 1, and not increase with elapsed time.

A forecast at x + y must advance the stock from the latest observed state: age earlier parking arrivals by the survival model and add estimated future parking arrivals. Future traffic is not known and needs an explicitly chosen traffic profile or other forecast, with uncertainty. The initial/overnight stock needs age or group assumptions too. Decide how re-anchoring adjusts the groups so it does not erase their age structure, and distinguish this forecast from an estimate for a later time that has already been observed.

## Where arrivals come from

Two related quantities are worth comparing, but they are not interchangeable: the first estimates parking arrivals, while the second tracks the net change in all vehicles within a boundary.

```
from counts:   arrivals(t) = inbound_count(t) * p(hour, day type)
from balance:  V(t) = V(t-1) + inbound(t) - outbound(t)
```

p is the share of entering vehicles that end up parking in our zone instead of driving through. Today there is no calibrated p: each directed count is distributed in full across polygons on each nonempty side of the mapper. The balance version needs no p, but it needs a closed cordon (a sensor on every road in and out, both directions) and very small bias, because bias piles up. As a rough size: 1% error on 1500 veh/h is 15 veh/h, which is 360 cars a day of drift per sensor. A cordon balance estimates change in all vehicles inside the boundary, not parking arrivals directly.

The available Tampere sensors do not establish a closed cordon, so an incomplete balance is at most a limited sanity check, not a direct measurement of the total.

## Getting the level right with scarce data

Since we see so little traffic, the live data should not have to produce the whole level. Use it for the deviation:

```
O(t) = prior(hour, day type, polygon type)  *  (observed_flow(t) / typical_flow(hour, day type)) ^ g
```

prior is the usual occupancy for that kind of place at that hour. typical_flow comes from the Digitraffic history for the same sensor, hour and day type. g is between 0 and 1 and says how much we trust the deviation (0 means ignore live traffic, 1 means follow it fully). The existing empty baseline table stores a resident-change value that the engine subtracts from cumulative net flow; simply filling it with positive occupancy levels would not implement this prior. Define the prior's meaning and integration separately.

The stock model and the prior should end up as one thing: the stock gives the time structure, the prior gives the level, and the live traffic nudges both. How exactly they are blended is open.

Also define the sensor aggregation, units, and behavior when observed or typical flow is missing or zero. Avoid applying the same traffic effect twice when combining the formula with the stock model.

If live garage counts ever become usable (Liipi, Finnpark), they act as anchors that pull the state back. That is optional and not needed to start.

## Units and time: check every one

This is where silent mistakes hide. Each item below is something to verify against the source docs and against real sample values.

- Rate versus count. TMS five minute values are in veh/h, so the count in one bin is value / 12. In the sample every 5 min value is a multiple of 12 (1344 veh/h is 112 cars), which fits.
- Hourly values. The 60MIN fixed values are the count over the previous full hour. At 08:36 UTC the sample shows a window of 07:00 to 08:00 UTC. So the value belongs to that window, not to the time we read it. Spread over bins it is N/12 per bin on average, and as a rate it is N veh/h. Mixing those up is a factor of 12.
- Fixed versus sliding. KIINTEA values change once per window, LIUKUVA values slide with every vehicle. The feed refreshes about once a minute, so a fixed window can be read up to 5 times. Key by window end and never mix the two types for one sensor.
- Direction versus lanes. At station 20002 lanes 1 to 3 add up to 432 + 540 + 372 = 1344, which equals the direction 1 value. Check that for every station we use. Some stations report one direction only, and in the sample 20002 has no fixed 5 min direction 2 value even though lanes 4 and 5 exist.
- Direction to compass heading. SUUNTA1 and SUUNTA2 need to be matched to the road bearing (Tien_suunta). A swap turns arrivals into departures without any error showing.
- Time zones. Digitraffic is UTC, Liipi has +03:00 or +02:00 offsets, Tampere rules like "8-18" are local time. Finland changed to winter time on 25 Oct 2026, so that day had 25 hours and anything keyed by local hour needs a defined rule. Easiest is to keep everything in UTC inside and convert only at the edges, with a clear definition of what an hour label means.
- Day types. Tampere rules have weekday, Saturday and Sunday columns, Liipi has BUSINESS_DAY, SATURDAY and SUNDAY. Holidays and eves (Christmas Eve, Midsummer Eve) need a decision. The holiday source marks every holiday as fixed=false, even New Year's Day, so do not use that flag, and check the list against an official calendar.
- Units in the Tampere fields. Max stay values like 0.5, 2, 4 and 10 are probably hours but 10 might be something else. Confirm. Also whether "8-18" means until 18:00 or until 18:59.
- Liipi rows. Check the timestamp of each row before using it. In the sample facility 1037 was last updated in 2023 and 1047 in 2024. Facility 1233 has capacity 0. Facility 401 has a softDeletedAt date but status IN_OPERATION.
- Raw history. The report says raw files exist for 2010 and 2020 while the docs say from Dec 2021, and 2015 gave a 403. The current probe reports HTTP status codes for partial requests; a status alone does not establish that a usable CSV exists. Open and inspect an actual file before believing the start date.
- Bad frames. Decide how to distinguish missing, stale and faulty readings, including timestamps of 1970-01-01 and empty sensor lists. The current TMS adapter rejects negative or non-finite rates and marks stale readings faulty; faulty or missing flows can be carried forward. It does not check lane capacity or explicitly classify epoch timestamps as missing.

### Source-code check

- The normalizer converts rate to count by multiplying by the bin length in hours: 1344 veh/h over five minutes gives 112. This verifies the arithmetic, not the provider's units or the sample rows.
- The TMS adapter selects fixed five-minute direction values and matches both window endpoints. It does not validate lane sums or prove that direction 1 follows `Tien_suunta`; the sensor catalogue currently assumes that direction 2 is opposite direction 1.
- The separate Helsinki hourly traffic adapter matches a row timestamp to the requested bin start and divides its count by that bin's length in hours. It does not distribute an hourly count across twelve five-minute bins. Confirm its source window semantics before using it. The current application compositions instead wire Digitraffic for both cities; the separately named Helsinki flow adapter is unimplemented.
- Bins use UTC instants, and the current daily reset is 04:00 UTC, not 04:00 Helsinki local time. The holiday provider classifies the Helsinki local date and ignores the `fixed` flag. The Helsinki hourly adapter infers offsets from local time and cannot distinguish the repeated local hour at the autumn clock change.
- Provider-specific claims in this section, including sample timestamps, lane counts, Liipi rows, road coverage and history dates, still need reproducible saved samples and provider documentation. They are not confirmed merely by reading the implementation.

## Capacity side

The stock is only as good as the capacity it is compared to.

- The Tampere WFS returned the same 1304 features and the same 18614 spaces from both layers we asked for. Do not add them together.
- The layer mixes car areas, bus, taxi, charging, disabled and motorcycle spaces. 17 features have no count.
- OSM has 600 parking elements in the box, only 120 with a capacity tag, and 226 marked private. Large garages show up in OSM with real numbers while the city polygon next to them has tiny ones (Frenckell is 370 in OSM and got matched with a 3 space polygon). The 50 m one-to-one matching sometimes picks the wrong pair, so the big ones need a manual look.
- Decide what we are estimating. Public car parking only, or everything, and how private, permit and customer-only spaces are treated. They hold cars that came in through the same sensors, so ignoring them changes the stock. Resident parking matters a lot, especially in Helsinki.
- Capacity changes over time, so keep it dated.

Code note: the current Tampere adapter requests one WFS layer, filters for general parking-area and parking-facility categories, and leaves missing or zero capacity unknown. It has no dated capacity inventory or OSM garage matching. The sample totals, missing-count figure and duplicate-layer claim above need the original data to verify.

## Tampere and Helsinki

The engine should not know which city it is in. Area, sensors, parking sources, local rules and holiday calendar are config and data, the math is shared.

Tampere we know a bit: few sensors inside the box, most on state roads, the city polygons are good for locations and counts.

Helsinki is mostly unknown and needs a proper look before we assume anything. Things to check:

- How many TMS stations are around the centre, and whether the city streets are covered at all. Digitraffic is mainly state roads, so the city may have its own counters.
- What the city publishes about parking spaces, zones and resident parking.
- Which facilities have live data in Liipi and from others.
- Whether the centre is closed enough (a peninsula, few entry roads) that a cordon balance becomes realistic.
- How different the day patterns are, because tau, w, p and the prior will not be the same as in Tampere.

## How the software should be shaped

Keep the parts separate so each one can be checked alone:

- Raw intake keeps what the source said, with the time we fetched it. No fixing here.
- Cleaning turns raw values into proper units and times and marks bad ones as missing.
- Supply inventory holds polygons and capacities, dated.
- Flow estimation turns cleaned counts into arrivals, with uncertainty attached.
- Stock model keeps the parked cars over time and persists its state.
- Output turns the stock into a per polygon estimate with an interval, and only clamps at the very end for display.

No city logic inside the math. Every value carries its time and its uncertainty. Output stays per polygon as decided, the internal stock can be per group if that is what the data can support.

Code note: the engine currently keeps a Gaussian variance, but does not produce an interval or include uncertainty in initial occupancy, mapping and parking likelihood. It treats arrivals and departures as independent when subtracting their variances, even though both are derived from the same sensor count; their covariance must be handled. The state itself is not clamped; only the projected score is clamped for display. The current estimate history and last-good flow store are in memory, not durable raw-data storage.

## To do

High priority: timestamps and forecasts.

- [ ] Define and preserve measurement windows, source measurement times, fetch times, quality and original timestamps across all traffic processing and imputation.
- [ ] Timestamp and persist state; define ordered processing, deduplication, corrections, gaps and restart recovery.
- [ ] Define estimate target time, generation time, source-time provenance, staleness policy and forecast-horizon uncertainty.
- [ ] Replace the future-time latest-snapshot fallback with a real timestamped forecast, or explicitly show that the result is last known or unknown.
- [ ] Agree any necessary shared UI/backend interface changes with the group.

Start logging.

- [ ] Store TMS stations/data every 5 minutes, raw, with fetch time.
- [ ] Store Liipi utilizations the same way, even though we do not use it yet.
- [ ] Keep dated snapshots of the parking polygons and the holiday list.

Go through the data by hand.

- [ ] Confirm 5 min and 60 min window handling with real rows.
- [ ] Resolve the Helsinki hourly adapter's timestamp and five-minute conversion before using it for estimates.
- [ ] Check direction against lane sums and bearing for every sensor used.
- [ ] Open a real raw history file and confirm the start date and time zone of the hour field.
- [ ] Settle the time zone and day type rules once, in one place.
- [ ] Check the Tampere field units (max stay, rule hours).

Go through the formulas by hand.

- [ ] Follow a few real sensor values through the normalizer, the weights and the accumulator with a calculator and compare.
- [ ] Confirm the net is really zero over all polygons per bin, and how the 04:00 reset and the clamp behave.
- [ ] Check the variance handling when arrivals and departures share the same count.
- [ ] Handle missed bins, restart recovery, and a reset crossed during an unprocessed gap.

Capacity.

- [ ] Decide what counts as public car parking and filter on it.
- [ ] Remove the duplicate layer, list the polygons with no count.
- [ ] Go through the big garages by hand and settle their capacity.

Stock model.

- [ ] Pick the first set of stay groups and write down where each number came from.
- [ ] Decide between exponential groups and fixed leave times.
- [ ] Calibrate the stay survival curve and initial stock; do not treat example probabilities as observed data.
- [ ] Replace the 04:00 reset with a prior and persisted state.
- [ ] Add p(hour, day type) with a documented starting value.
- [ ] Decide how the stock and the prior are blended.
- [ ] Keep state unclamped and define a meaningful uncertainty interval at the output.
- [ ] Define future traffic inputs and advance stock to the selected future time instead of reusing the latest snapshot.

Helsinki.

- [ ] Do the list from the Helsinki section above.
- [ ] Move area and source settings into per city config.

## Open questions

- Do we want per polygon state, or per group with a split inside the group by capacity?
- Where do stay length numbers come from for each city?
- How much do we trust a closed cordon in Helsinki compared to the prior?
- Do private spaces get their own bucket in the stock?
