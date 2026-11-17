#pragma once

#include "common/units.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/data_quality.hpp"

#include <string>

namespace parkere::math::traffic {

/** A measured vehicle rate for a sensor direction and fixed time bin. */
struct RawFlowObservation {
    std::string sensorId;
    int direction;
    timebase::TimeBin bin;
    common::RateVehPerHour rate;
    DataQuality quality;
};

}  // namespace parkere::math::traffic
