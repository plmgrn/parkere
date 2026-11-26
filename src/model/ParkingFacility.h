#pragma once

/**
 * @file ParkingFacility.h
 * @brief Defines the Qt-free parking-facility data type.
 */

#include "domain/geo/geo_point.hpp"

#include <optional>
#include <string>

/**
 * @brief Describes a parking facility and its reported availability.
 * @note Availability fields may be absent when the source has no valid report.
 */
struct ParkingFacility {
    std::string id;
    std::string name;
    parkere::geo::GeoPoint position;
    std::string status;
    std::optional<int> capacity;
    std::optional<int> spacesAvailable;
    std::optional<int> reportedCapacity;
    std::string utilizationTime;
    std::string usage;
    std::optional<bool> openNow;
};
