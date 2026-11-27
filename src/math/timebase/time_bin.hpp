/**
 * @file time_bin.hpp
 * @brief Declares the math namespace alias for fixed time intervals.
 */

#pragma once

#include "../../domain/traffic/time_bin.hpp"

namespace parkere::math::timebase {

/**
 * @brief Math namespace alias for the domain time-bin type.
 * @owner The definition is in domain/traffic/time_bin.hpp.
 */
using TimeBin = ::parkere::traffic::TimeBin;

}  // namespace parkere::math::timebase
