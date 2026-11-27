# Math module

The Math module provides reusable, UI-free calculations for traffic normalization,
sensor-to-parking-area attribution, state estimation, and estimate construction.
It consumes standard C++ values from Domain and Common; parsing, network access,
application orchestration, and UI formatting belong to other components.

The required `parkere_math` target aggregates its compiled module targets and
depends on `parkere_domain` and `parkere_common`. The backend estimation service
uses the Math engine. The application currently passes an empty resident-baseline
table, so resident-profile adjustment is not populated.

See the [Math design document](../../docs/parkere-math-design.md) for the module
dependencies, calculation model, and current limitations.
