#pragma once

#include "domain/geo/geo_point.hpp"
#include "domain/parking/facility_ref.hpp"

#include <optional>
#include <string>
#include <vector>

namespace parkere::parking {

/** Shared parking geometry and math inputs for a parking area. */
struct ParkingPolygon {
    std::string id;
    geo::GeoPoint centroid;
    std::optional<double> capacity;
    std::vector<FacilityRef> facilities; //parking halls in the polygon
    std::vector<geo::GeoPoint> vertices;
    std::string displayName; // WFS address for display; id remains the operational identity.
};

}  // namespace parkere::parking
