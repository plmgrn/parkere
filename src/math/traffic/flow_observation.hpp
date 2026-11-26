/**
 * @file flow_observation.hpp
 * @brief Declares count-based traffic observations.
 */

#pragma once

#include "stats/gaussian.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/data_quality.hpp"

#include <string>

namespace parkere::math::traffic {

/**
 * @brief A count-based vehicle observation after flow normalization.
 * @note The Gaussian mean represents vehicles in the bin; its variance follows
 * the count model selected by the normalizer.
 */
struct FlowObservation {
    std::string sensorId;
    int direction;
    timebase::TimeBin bin;
    stats::Gaussian vehicles;
    DataQuality quality;
};

}  // namespace parkere::math::traffic
