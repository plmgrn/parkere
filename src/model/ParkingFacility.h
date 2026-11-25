#pragma once

#include "domain/geo/geo_point.hpp"

#include <optional>
#include <string>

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
