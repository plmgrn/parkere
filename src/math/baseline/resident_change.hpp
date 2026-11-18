#pragma once

#include "stats/gaussian.hpp"
#include "timebase/day_type.hpp"

#include <cstddef>
#include <string>

namespace parkere::math::baseline {

/** Describes expected resident-related occupancy change for a profile slot. */
struct ResidentChange {
    std::string polygonId;
    timebase::DayType dayType;
    std::size_t slot;
    stats::Gaussian change;
};

}  // namespace parkere::math::baseline
