#pragma once

namespace parkere::math::engine {

/** Configures how long the engine carries a last-good flow observation. */
struct ImputationPolicy {
    int maxCarryBins = 3; // maximum age of a carried flow, in bins
    double varianceInflation = 4.0; // multiplier applied to carried variance
};

}  // namespace parkere::math::engine
