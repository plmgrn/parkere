#pragma once

/**
 * @file time_types.hpp
 * @brief Defines the time types exposed by backend ports.
 */

#include <chrono>

#include "math/timebase/day_type.hpp"
#include "math/timebase/time_bin.hpp"

namespace parkere::backend {

/**
 * @brief Backend time point with second resolution.
 * @note Uses the system-clock time basis shared with TimeBin.
 */
using TimePoint = std::chrono::sys_seconds;

/** @brief Backend alias for a math-library time bin. */
using TimeBin = ::parkere::math::timebase::TimeBin;

/** @brief Backend alias for a calendar day classification. */
using DayType = ::parkere::math::timebase::DayType;

}  // namespace parkere::backend
