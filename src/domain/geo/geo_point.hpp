#pragma once

namespace parkere::geo {

/** A geographic point in longitude and latitude degrees. */
struct GeoPoint {
    double lon = 0.0;
    double lat = 0.0;
};

}  // namespace parkere::geo
