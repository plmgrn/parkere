#pragma once

/**
 * @file imputation_policy.hpp
 * @brief Declares the engine's last-good-flow carry-forward policy.
 */

namespace parkere::math::engine {

/**
 * @brief Configures how long the engine carries a last-good flow observation.
 */
struct ImputationPolicy {
    /** @brief Maximum age of a carried observation, in bins. */
    int maxCarryBins = 3;
    /** @brief Multiplier applied to carried-observation variance; must be at least 1. */
    double varianceInflation = 4.0;
};

}  // namespace parkere::math::engine
