/**
 * @file directed_sensor.hpp
 * @brief Defines metadata for one directed traffic sensor.
 */

#pragma once

#include "common/units.hpp"
#include "domain/geo/geo_point.hpp"

#include <string>

namespace parkere::traffic {

/**
 * @brief Identifies one sensor direction and its resolved heading.
 * @note @c direction is an opaque identity; @c headingDeg is the compass
 * heading in degrees.
 * @owner The domain owns the shared directed-sensor metadata type.
 */
struct DirectedSensor {
    std::string id;
    int direction;
    parkere::geo::GeoPoint position;
    common::Degrees headingDeg;
};

}  // namespace parkere::traffic
