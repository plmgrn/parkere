#pragma once

/**
 * @file time_types.hpp
 * @brief Defines the time types exposed by backend ports.
 */

#include <chrono>

#include "domain/traffic/time_bin.hpp"
#include "math/timebase/day_type.hpp"

namespace parkere::backend {

/**
 * @brief Backend time point with second resolution.
 * @note Uses the system-clock time basis shared with the domain TimeBin.
 * @note Shared epoch and local-calendar conversions are defined in common/time_utils.hpp.
 * @owner This is the backend's single second-resolution time-point alias.
 * @policy The domain owns shared bin boundaries and interval semantics.
 * @unverified Conversion from UI milliseconds to this second-resolution type may lose fractions.
 */
using TimePoint = std::chrono::sys_seconds;

/**
 * @brief Backend alias for the domain time-bin type.
 * @owner The definition is in domain/traffic/time_bin.hpp.
 */
using TimeBin = ::parkere::traffic::TimeBin;

/** @brief Backend alias for a calendar day classification. */
using DayType = ::parkere::math::timebase::DayType;

}  // namespace parkere::backend
