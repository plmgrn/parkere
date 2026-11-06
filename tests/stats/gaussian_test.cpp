#include "stats/gaussian.hpp"

#include <gtest/gtest.h>

#include "test_helpers.hpp"

namespace parkere::math::stats {

TEST(GaussianTest, AddsIndependentMeansAndVariances) {
    const Gaussian result = Gaussian{1.0, 2.0}.add({3.0, 4.0});

    //Independent Gaussians add componentwise: 1 + 3 = 4 and 2 + 4 = 6.
    expectNear(result.mean, 4.0, 0.0, 0.0);
    expectNear(result.variance, 6.0, 0.0, 0.0);
}

TEST(GaussianTest, ScalesMeanAndVarianceBySquare) {
    const Gaussian result = Gaussian{2.0, 3.0}.scale(-2.0);

    //Scaling gives mean 2 * -2 = -4 and variance 3 * (-2)^2 = 12.
    expectNear(result.mean, -4.0, 0.0, 0.0);
    expectNear(result.variance, 12.0, 0.0, 0.0);
}

}  // namespace parkere::math::stats
