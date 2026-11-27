/**
 * @file parkere_config.hpp
 * @brief Defines shared composition configuration values.
 */

#pragma once

#include <chrono>
#include <cstddef>

namespace parkere::common::config {

/**
 * @brief Number of complete estimation bins retained in history.
 * @owner This is the single configured history capacity.
 * @note The value is counted in bins.
 */
inline constexpr std::size_t kHistoryCapacityBins = 576;

/**
 * @brief Duration of one estimation bin.
 * @owner This is the single configured estimation-bin duration.
 * @note The value is five minutes.
 */
inline constexpr std::chrono::minutes kEstimationBinLength{5};

/**
 * @brief Duration currently named as the maximum carry-forward age.
 * @owner This is the single composition value for this duration.
 * @unverified The composition passes this value as EngineConfig::dailyResetTime;
 * its relationship to ImputationPolicy::maxCarryBins is unverified.
 */
inline constexpr std::chrono::hours kMaxCarryForward{4};

}  // namespace parkere::common::config
