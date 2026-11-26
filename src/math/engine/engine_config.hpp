#pragma once

/**
 * @file engine_config.hpp
 * @brief Declares the engine's time-bin and daily-reset configuration.
 */

#include <chrono>

namespace parkere::math::engine {

/**
 * @brief Configures the expected bin cadence and daily cumulative-state reset.
 * @note Reset handling is performed at bin granularity. Bins should align with
 * the reset instant so a bin does not contain measurements from both sides of it.
 */
struct EngineConfig {
    /** @brief Fixed integration-window length. */
    std::chrono::seconds binLength{std::chrono::minutes(5)};
    /** @brief Daily reset time after midnight in the TimeBin clock basis. */
    std::chrono::seconds dailyResetTime{std::chrono::hours(4)};
};

}  // namespace parkere::math::engine
