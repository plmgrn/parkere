/**
 * @file parking_polygon.hpp
 * @brief Declares shared parking geometry and math inputs for a parking area.
 */

#pragma once

#include "domain/geo/geo_point.hpp"
#include "domain/parking/facility_ref.hpp"
#include "domain/parking/parking_ids.hpp"

#include <optional>
#include <vector>

namespace parkere::parking {

/**
 * @brief Shared parking geometry and math inputs for a parking area.
 */
struct ParkingPolygon {
    /** @policy Stores the canonical identifier defined by ParkingAreaId. */
    ParkingAreaId id;
    geo::GeoPoint centroid;
    std::optional<double> capacity;
    std::vector<FacilityRef> facilities; //parking halls in the polygon
    std::vector<geo::GeoPoint> vertices;
};

}  // namespace parkere::parking
