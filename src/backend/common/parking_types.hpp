#pragma once

/**
 * @file parking_types.hpp
 * @brief Defines parking types exposed by backend ports.
 */

#include "domain/parking/parking_polygon.hpp"

namespace parkere::backend {

/** @brief Backend alias for a shared parking polygon. */
using ParkingPolygon = ::parkere::parking::ParkingPolygon;

}  // namespace parkere::backend
