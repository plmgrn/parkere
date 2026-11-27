#pragma once

/**
 * @file engine_config.hpp
 * @brief Declares the engine's time-bin and daily-reset configuration.
 */

#include "common/parkere_config.hpp"

#include <chrono>

namespace parkere::math::engine {

/**
 * @brief Configures the expected bin cadence and daily cumulative-state reset.
 * @note Reset handling is performed at bin granularity. Bins should align with
 * the reset instant so a bin does not contain measurements from both sides of it.
 * @assumption Callers align bin boundaries with the configured daily reset.
 * @unverified The composition value named kMaxCarryForward is supplied as
 * dailyResetTime; its relation to ImputationPolicy::maxCarryBins is unverified.
 */
struct EngineConfig {
    /** @brief Fixed integration-window length, using the shared configured value. */
    std::chrono::seconds binLength{::parkere::common::config::kEstimationBinLength};
    /** @brief Daily reset time after midnight in the TimeBin clock basis. */
    std::chrono::seconds dailyResetTime{::parkere::common::config::kMaxCarryForward};
};

}  // namespace parkere::math::engine
