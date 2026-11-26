#include "geo/geodesy.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace parkere::math::geo {
namespace {

constexpr double earthRadiusMeters = 6371000.0;

/**
 * @brief Converts an angle from degrees to radians.
 * @param degrees The angle in degrees.
 * @return The angle in radians.
 */
[[nodiscard]] double toRadians(double degrees) {
    return degrees * std::numbers::pi / 180.0;
}

}  // namespace

common::Meters distanceMeters(
    const parkere::geo::GeoPoint& a,
    const parkere::geo::GeoPoint& b) {
    const double latA = toRadians(a.lat);
    const double latB = toRadians(b.lat);
    const double deltaLat = toRadians(b.lat - a.lat);
    const double deltaLon = toRadians(b.lon - a.lon);

    const double haversine = std::sin(deltaLat / 2.0) * std::sin(deltaLat / 2.0)
        + std::cos(latA) * std::cos(latB)
            * std::sin(deltaLon / 2.0) * std::sin(deltaLon / 2.0);
    const double centralAngle = 2.0 * std::atan2(
        std::sqrt(std::clamp(haversine, 0.0, 1.0)),
        std::sqrt(std::clamp(1.0 - haversine, 0.0, 1.0)));

    return common::Meters(earthRadiusMeters * centralAngle);
}

common::Degrees bearingDegrees(
    const parkere::geo::GeoPoint& a,
    const parkere::geo::GeoPoint& b) {
    const double latA = toRadians(a.lat);
    const double latB = toRadians(b.lat);
    const double deltaLon = toRadians(b.lon - a.lon);
    const double y = std::sin(deltaLon) * std::cos(latB);
    const double x = std::cos(latA) * std::sin(latB)
        - std::sin(latA) * std::cos(latB) * std::cos(deltaLon);
    const double bearing = std::atan2(y, x) * 180.0 / std::numbers::pi;
    const double normalized = std::fmod(bearing + 360.0, 360.0);

    return common::Degrees(normalized);
}

}  // namespace parkere::math::geo
