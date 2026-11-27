#pragma once

/**
 * @file geodesy.hpp
 * @brief Declares geographic distance and bearing calculations.
 */

#include "common/units.hpp"
#include "domain/geo/geo_point.hpp"

namespace parkere::math::geo {

/**
 * @brief Calculates the great-circle distance between two points.
 * @param a The starting point.
 * @param b The destination point.
 * @return The distance in meters.
 * @note Uses the haversine formula and a spherical Earth model.
 * @owner This is the canonical geodesic distance helper.
 */
[[nodiscard]] common::Meters distanceMeters(const parkere::geo::GeoPoint& a,
                                            const parkere::geo::GeoPoint& b);

/**
 * @brief Calculates the initial bearing from a to b.
 * @param a The starting point.
 * @param b The destination point.
 * @return The initial bearing in degrees.
 * @note The result is normalized to the range [0, 360).
 * @owner This is the canonical geodesic bearing helper.
 */
[[nodiscard]] common::Degrees bearingDegrees(const parkere::geo::GeoPoint& a,
                                             const parkere::geo::GeoPoint& b);

}  // namespace parkere::math::geo
