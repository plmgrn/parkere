#pragma once

#include "common/units.hpp"
#include "domain/geo/geo_point.hpp"

namespace parkere::math::geo {

/**
 * Calculates the great-circle distance between two points using the haversine formula.
 * @param a The starting point.
 * @param b The destination point.
 * @return The distance in meters.
 */
[[nodiscard]] common::Meters distanceMeters(const parkere::geo::GeoPoint& a,
                                            const parkere::geo::GeoPoint& b);

/**
 * Calculates the initial bearing from a to b, normalized to the range [0, 360).
 * @param a The starting point.
 * @param b The destination point.
 * @return The initial bearing in degrees.
 */
[[nodiscard]] common::Degrees bearingDegrees(const parkere::geo::GeoPoint& a,
                                             const parkere::geo::GeoPoint& b);

}  // namespace parkere::math::geo
