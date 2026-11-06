#pragma once

#include "timebase/day_type.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/raw_flow_observation.hpp"

#include <vector>

namespace parkere::math::engine {

/** Supplies the measurements and calendar classification for one engine step. */
struct StepInput {
    timebase::TimeBin bin;
    timebase::DayType dayType;
    std::vector<traffic::RawFlowObservation> flows;
};

}  // namespace parkere::math::engine
