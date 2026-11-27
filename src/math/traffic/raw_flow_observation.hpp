/**
 * @file raw_flow_observation.hpp
 * @brief Declares the math namespace alias for raw traffic observations.
 */

#pragma once

#include "../../domain/traffic/raw_flow_observation.hpp"

namespace parkere::math::traffic {

/**
 * @brief Math namespace alias for the domain raw-flow observation type.
 * @owner The definition is in domain/traffic/raw_flow_observation.hpp.
 */
using RawFlowObservation = ::parkere::traffic::RawFlowObservation;

}  // namespace parkere::math::traffic
