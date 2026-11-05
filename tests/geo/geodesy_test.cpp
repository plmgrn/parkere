#include "geo/geodesy.hpp"

#include <cmath>
#include <gtest/gtest.h>

#include "test_helpers.hpp"

namespace parkere::math::geo {
namespace {

constexpr double pi = 3.14159265358979323846;

}  // namespace

TEST(GeodesyTest, ComputesOneDegreeLatitudeDistanceAndNorthBearing) {
    const parkere::geo::GeoPoint start{23.7675, 61.50};
    const parkere::geo::GeoPoint end{23.7675, 61.51};
    const double distance = distanceMeters(start, end).value();

    //One latitude degree is about pi * 6,371,000 / 180 = 111,195 m; 0.01 degree is about 1,112 m.
    expectNear(distance, 1112.0, 0.005, 0.0);
    expectNear(bearingDegrees(start, end).value(), 0.0, 0.0, 0.05);
}

TEST(GeodesyTest, ComputesEastwardBearing) {
    const parkere::geo::GeoPoint start{23.7675, 61.5};
    const double longitudeDelta =
        1000.0 / (6371000.0 * std::cos(61.5 * pi / 180.0)) * 180.0 / pi;
    const parkere::geo::GeoPoint end{start.lon + longitudeDelta, start.lat};

    //Equal-latitude motion east has a bearing close to 90 degrees; this chosen delta spans about 1 km.
    expectNear(distanceMeters(start, end).value(), 1000.0, 0.005, 0.0);
    expectNear(bearingDegrees(start, end).value(), 90.0, 0.0, 0.05);
}

TEST(GeodesyTest, BearingIsNormalizedAndIdenticalPointsHaveZeroDistance) {
    const parkere::geo::GeoPoint point{23.7675, 61.5};
    const double bearing = bearingDegrees({23.7675, 61.5}, {23.7675, 61.51}).value();

    //The implementation wraps bearings with modulo 360, and identical points have haversine distance 0.
    EXPECT_GE(bearing, 0.0);
    EXPECT_LT(bearing, 360.0);
    expectNear(distanceMeters(point, point).value(), 0.0, 0.0, 0.0);
    EXPECT_TRUE(std::isfinite(distanceMeters(point, point).value()));
}

}  // namespace parkere::math::geo
