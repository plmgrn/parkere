#pragma once

namespace parkere::geo {

/**
 * @brief A geographic point in longitude and latitude degrees.
 * @unverified The value type does not enforce WGS84 coordinate ranges.
 */
struct GeoPoint {
    double lon = 0.0;
    double lat = 0.0;
};

}  // namespace parkere::geo
