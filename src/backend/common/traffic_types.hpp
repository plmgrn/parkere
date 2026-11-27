#pragma once

/**
 * @file traffic_types.hpp
 * @brief Defines traffic types exposed by backend ports.
 */

#include "../../domain/traffic/directed_sensor.hpp"
#include "../../domain/traffic/raw_flow_observation.hpp"

namespace parkere::backend {

/**
 * @brief Backend alias for the domain directed-sensor type.
 * @owner The definition is in domain/traffic/directed_sensor.hpp.
 */
using DirectedSensor = ::parkere::traffic::DirectedSensor;

/**
 * @brief Backend alias for the domain raw-flow observation type.
 * @owner The definition is in domain/traffic/raw_flow_observation.hpp.
 */
using RawFlowObservation = ::parkere::traffic::RawFlowObservation;

}  // namespace parkere::backend
