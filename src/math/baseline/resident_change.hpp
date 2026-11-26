/**
 * @file resident_change.hpp
 * @brief Declares resident-related occupancy changes for profile slots.
 */

#pragma once

#include "stats/gaussian.hpp"
#include "timebase/day_type.hpp"

#include <cstddef>
#include <string>

namespace parkere::math::baseline {

/** @brief Describes expected resident-related occupancy change for a profile slot. */
struct ResidentChange {
    /** @brief Identifier of the parking polygon. */
    std::string polygonId;
    /** @brief Profile day type for this change. */
    timebase::DayType dayType;
    /** @brief Zero-based profile slot within the day. */
    std::size_t slot;
    /** @brief Gaussian resident-related occupancy change. */
    stats::Gaussian change;
};

}  // namespace parkere::math::baseline
