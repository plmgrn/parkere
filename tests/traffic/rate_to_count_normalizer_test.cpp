#include "traffic/rate_to_count_normalizer.hpp"

#include <chrono>
#include <cmath>
#include <limits>
#include <string>

#include <gtest/gtest.h>

#include "test_helpers.hpp"

namespace parkere::math::traffic {
namespace {

using namespace std::chrono;

/** Creates a fixed observation with the requested flow, time, rate, and quality. */
RawFlowObservation observation(
    const char* sensor,
    timebase::TimeBin bin,
    double rate,
    DataQuality quality = DataQuality::Ok) {
    return {sensor, 1, bin, common::RateVehPerHour{rate}, quality};
}

}  // namespace

TEST(RateToCountNormalizerTest, ConvertsFiveMinuteRateToPoissonCount) {
    const timebase::TimeBin bin{sys_seconds{seconds{600}}, minutes{5}};
    const std::vector<RawFlowObservation> input{
        observation("s", bin, 1344.0)};
    const auto result = RateToCountNormalizer{}.normalize(input, bin);

    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->size(), 1U);
    //1344 vehicles/hour * (5/60) hour = 112 vehicles, with Poisson variance 112.
    expectNear(result.value()->front().vehicles.mean, 112.0, 0.0, 1e-12);
    expectNear(result.value()->front().vehicles.variance, 112.0, 0.0, 1e-12);
}

TEST(RateToCountNormalizerTest, SixtyMinuteCountEqualsRateAndCopiesQuality) {
    const timebase::TimeBin bin{sys_seconds{seconds{600}}, minutes{60}};
    const std::vector<RawFlowObservation> input{
        observation("s", bin, 60.0, DataQuality::Imputed)};
    const auto result = RateToCountNormalizer{}.normalize(input, bin);

    ASSERT_TRUE(result.ok());
    //60 vehicles/hour * 1 hour = 60 vehicles; Poisson variance is also 60.
    expectNear(result.value()->front().vehicles.mean, 60.0, 0.0, 0.0);
    expectNear(result.value()->front().vehicles.variance, 60.0, 0.0, 0.0);
    EXPECT_EQ(result.value()->front().quality, DataQuality::Imputed);
}

TEST(RateToCountNormalizerTest, RejectsMismatchedWindowStartOrLength) {
    const timebase::TimeBin bin{sys_seconds{seconds{600}}, minutes{5}};
    const std::vector<RawFlowObservation> wrongStart{
        observation("s", {bin.start + minutes{1}, bin.length}, 60.0)};
    const std::vector<RawFlowObservation> wrongLength{
        observation("s", {bin.start, minutes{10}}, 60.0)};

    EXPECT_FALSE(RateToCountNormalizer{}.normalize(wrongStart, bin).ok());
    EXPECT_FALSE(RateToCountNormalizer{}.normalize(wrongLength, bin).ok());
}

TEST(RateToCountNormalizerTest, InvalidRatesReportTheirInputIndex) {
    const timebase::TimeBin bin{sys_seconds{seconds{600}}, minutes{5}};
    const double invalidRates[]{
        -1.0,
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()};

    for (double rate : invalidRates) {
        const std::vector<RawFlowObservation> input{
            observation("valid", bin, 0.0),
            observation("bad", bin, rate)};
        const auto result = RateToCountNormalizer{}.normalize(input, bin);

        ASSERT_FALSE(result.ok());
        ASSERT_NE(result.error(), nullptr);
        EXPECT_EQ(result.error()->code, common::Error::Code::InvalidArgument);
        EXPECT_NE(result.error()->message.find("#1"), std::string::npos);
    }
}

TEST(RateToCountNormalizerTest, RejectsNonpositiveBinAndAcceptsEmptyInput) {
    const timebase::TimeBin positive{sys_seconds{seconds{600}}, minutes{5}};
    const std::vector<RawFlowObservation> empty;
    const auto emptyResult = RateToCountNormalizer{}.normalize(empty, positive);

    ASSERT_TRUE(emptyResult.ok());
    EXPECT_TRUE(emptyResult.value()->empty());

    const timebase::TimeBin zero{positive.start, seconds{0}};
    const timebase::TimeBin negative{positive.start, seconds{-1}};
    EXPECT_FALSE(RateToCountNormalizer{}.normalize(empty, zero).ok());
    EXPECT_FALSE(RateToCountNormalizer{}.normalize(empty, negative).ok());
}

TEST(RateToCountNormalizerTest, RejectsDefaultConstructedBin) {
    const timebase::TimeBin bin;
    EXPECT_EQ(bin.length, seconds::zero());
    EXPECT_EQ(bin.end(), bin.start);
    EXPECT_FALSE(RateToCountNormalizer{}.normalize({}, bin).ok());
}

}  // namespace parkere::math::traffic
