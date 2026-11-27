/**
 * @file raw_flow_observation.hpp
 * @brief Defines raw rate-based traffic source observations.
 */

#pragma once

#include "common/units.hpp"
#include "domain/traffic/data_quality.hpp"
#include "domain/traffic/time_bin.hpp"

#include <string>

namespace parkere::traffic {

/**
 * @brief A measured vehicle rate for a sensor direction and fixed time bin.
 * @note The rate is expressed in vehicles per hour; the bin identifies the
 * measurement window.
 * @owner The domain owns the raw traffic source observation type.
 */
struct RawFlowObservation {
    std::string sensorId;
    int direction;
    TimeBin bin;
    common::RateVehPerHour rate;
    DataQuality quality;
};

}  // namespace parkere::traffic
