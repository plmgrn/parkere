/**
 * @file directed_sensor.hpp
 * @brief Declares the math namespace alias for directed sensor metadata.
 */

#pragma once

#include "../../domain/traffic/directed_sensor.hpp"

namespace parkere::math::traffic {

/**
 * @brief Math namespace alias for the domain directed-sensor type.
 * @owner The definition is in domain/traffic/directed_sensor.hpp.
 */
using DirectedSensor = ::parkere::traffic::DirectedSensor;

}  // namespace parkere::math::traffic
