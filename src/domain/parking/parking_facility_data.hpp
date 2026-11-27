#pragma once

/**
 * @file parking_facility_data.hpp
 * @brief Declares shared data for a parking facility and its latest report.
 */

#include "domain/geo/geo_point.hpp"
#include "domain/parking/parking_ids.hpp"

#include <optional>
#include <string>

namespace parkere::parking {

/**
 * @brief Describes a parking facility and its reported availability.
 * @note Availability fields may be absent when the source has no valid report.
 */
struct ParkingFacilityData {
    /** @policy Stores the canonical identifier defined by ParkingFacilityId. */
    ParkingFacilityId id;
    std::string name;
    geo::GeoPoint position;
    std::string status;
    std::optional<int> capacity;
    std::optional<int> spacesAvailable;
    std::optional<int> reportedCapacity;
    std::string utilizationTime;
    std::string usage;
    std::optional<bool> openNow;
};

} // namespace parkere::parking
