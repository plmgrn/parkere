#pragma once

#include "common/units.hpp"
#include "domain/geo/geo_point.hpp"

#include <string>

namespace parkere::math::traffic {

/** Identifies one sensor direction and its already-resolved heading. */
struct DirectedSensor {
    std::string id;
    int direction;
    parkere::geo::GeoPoint position;
    common::Degrees headingDeg;
};

}  // namespace parkere::math::traffic
