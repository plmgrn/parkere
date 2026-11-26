/**
 * @file raw_flow_observation.hpp
 * @brief Declares raw rate-based traffic observations.
 */

#pragma once

#include "common/units.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/data_quality.hpp"

#include <string>

namespace parkere::math::traffic {

/**
 * @brief A measured vehicle rate for a sensor direction and fixed time bin.
 * @note The rate is expressed in vehicles per hour; the bin identifies the
 * measurement window.
 */
struct RawFlowObservation {
    std::string sensorId;
    int direction;
    timebase::TimeBin bin;
    common::RateVehPerHour rate;
    DataQuality quality;
};

}  // namespace parkere::math::traffic
