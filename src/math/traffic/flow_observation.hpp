#pragma once

#include "stats/gaussian.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/data_quality.hpp"

#include <string>

namespace parkere::math::traffic {

/** A count-based vehicle observation after flow normalization. */
struct FlowObservation {
    std::string sensorId;
    int direction;
    timebase::TimeBin bin;
    stats::Gaussian vehicles;
    DataQuality quality;
};

}  // namespace parkere::math::traffic
