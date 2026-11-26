#pragma once

/**
 * @file parking_types.hpp
 * @brief Defines parking types exposed by backend ports.
 */

#include "domain/parking/parking_area_data.hpp"

namespace parkere::backend {

/** @brief Backend alias for a shared parking polygon. */
using ParkingPolygon = ::parkere::parking::ParkingPolygon;
using ParkingAreaData = ::parkere::parking::ParkingAreaData;

}  // namespace parkere::backend
