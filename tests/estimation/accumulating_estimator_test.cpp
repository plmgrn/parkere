#include "estimation/accumulating_estimator.hpp"

#include <gtest/gtest.h>

#include "test_helpers.hpp"

namespace parkere::math::estimation {

TEST(AccumulatingEstimatorTest, AppliesArrivalAndDepartureNetAcrossSteps) {
    const AccumulatingEstimator estimator;
    const PolygonState initial{parkere::parking::ParkingAreaId{"p"}, {0.0, 0.0}};
    const PolygonState afterFirst =
        estimator.advance(initial, {10.0, 10.0}, {4.0, 4.0});
    const PolygonState afterSecond =
        estimator.advance(afterFirst, {0.0, 0.0}, {6.0, 6.0});

    //First mean net is 10 - 4 = 6 and variance is 10 + 4 = 14; second subtracts 6 and adds variance 6.
    expectNear(afterFirst.cumulativeNet.mean, 6.0, 0.0, 0.0);
    expectNear(afterFirst.cumulativeNet.variance, 14.0, 0.0, 0.0);
    //Second mean is 6 + 0 - 6 = 0 and independent variance is 14 + 0 + 6 = 20.
    expectNear(afterSecond.cumulativeNet.mean, 0.0, 0.0, 0.0);
    expectNear(afterSecond.cumulativeNet.variance, 20.0, 0.0, 0.0);
}

}  // namespace parkere::math::estimation
