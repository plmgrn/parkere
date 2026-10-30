#pragma once

#include <chrono>

namespace parkere::math::engine {

/**
 * Configures the expected bin cadence and daily cumulative-state reset.
 * The reset time is interpreted in the clock basis represented by TimeBin.
 */
struct EngineConfig {
    std::chrono::seconds binLength{std::chrono::minutes(5)}; // fixed integration window
    std::chrono::seconds dailyResetTime{std::chrono::hours(4)}; // reset time after midnight
};

}  // namespace parkere::math::engine
