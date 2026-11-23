#pragma once

#include "domain/geo/geo_point.hpp"
#include "domain/parking/facility_ref.hpp"

#include <optional>
#include <string>
#include <vector>

namespace parkere::parking {

struct ParkingRestrictions {
    std::optional<std::string> type;
    std::optional<std::string> maximumStay;
    std::optional<std::string> paidWeekdays;
    std::optional<std::string> paidSaturday;
    std::optional<std::string> paidSunday;
    std::optional<std::string> parkingDiscWeekdays;
    std::optional<std::string> parkingDiscSaturday;
    std::optional<std::string> parkingDiscSunday;
};

/** Shared parking geometry and math inputs for a parking area. */
struct ParkingPolygon {
    std::string id;
    geo::GeoPoint centroid;
    std::optional<double> capacity;
    std::vector<FacilityRef> facilities; //parking halls in the polygon
    std::vector<geo::GeoPoint> vertices;
    std::string displayName; // WFS address for display; id remains the operational identity.
    std::optional<ParkingRestrictions> restrictions;
};

}  // namespace parkere::parking
