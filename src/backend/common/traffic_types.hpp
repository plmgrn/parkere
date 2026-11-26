#pragma once

/**
 * @file traffic_types.hpp
 * @brief Defines traffic types exposed by backend ports.
 */

#include "math/traffic/directed_sensor.hpp"
#include "math/traffic/raw_flow_observation.hpp"

namespace parkere::backend {

/** @brief Backend alias for a directed traffic sensor. */
using DirectedSensor = ::parkere::math::traffic::DirectedSensor;

/** @brief Backend alias for a raw traffic-flow observation. */
using RawFlowObservation = ::parkere::math::traffic::RawFlowObservation;

}  // namespace parkere::backend
