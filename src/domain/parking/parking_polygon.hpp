#pragma once

#include "domain/geo/geo_point.hpp"
#include "domain/parking/facility_ref.hpp"

#include <string>
#include <vector>

namespace parkere::parking {

/** Represents a parking area by identifier, centroid, capacity, and facilities. */
struct ParkingPolygon {
    std::string id;
    geo::GeoPoint centroid;
    double capacity;
    std::vector<FacilityRef> facilities; //parking halls in the polygon
};

}  // namespace parkere::parking
