#pragma once

/**
 * @file step_input.hpp
 * @brief Declares the measurements and calendar classification for an engine step.
 */

#include "timebase/day_type.hpp"
#include "timebase/time_bin.hpp"
#include "../traffic/raw_flow_observation.hpp"

#include <vector>

namespace parkere::math::engine {

/**
 * @brief Supplies the measurements and calendar classification for one engine step.
 */
struct StepInput {
    /** @brief Fixed time interval represented by this step. */
    timebase::TimeBin bin;
    /** @brief Calendar classification used to select the baseline profile. */
    timebase::DayType dayType;
    /** @brief Raw measurements; absent expected flows are treated as missing. */
    std::vector<traffic::RawFlowObservation> flows;
};

}  // namespace parkere::math::engine
