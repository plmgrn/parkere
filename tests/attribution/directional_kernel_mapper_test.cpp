#include "attribution/directional_kernel_mapper.hpp"

#include <cmath>
#include <limits>
#include <numeric>

#include <gtest/gtest.h>

#include "test_helpers.hpp"

namespace parkere::math::attribution {
namespace {

/** Builds a polygon with the supplied id, centroid, and capacity. */
parkere::parking::ParkingPolygon polygon(
    std::string id,
    parkere::geo::GeoPoint centroid,
    double capacity = 1.0) {
    return {parkere::parking::ParkingAreaId{std::move(id)}, centroid, capacity, {}, {}};
}

/** Builds one directed sensor with the supplied resolved heading. */
traffic::DirectedSensor sensor(
    double heading,
    parkere::geo::GeoPoint position = {0.0, 0.0}) {
    return {"sensor", 1, position, common::Degrees{heading}};
}

/** Returns the approximate longitude delta for a distance at the equator. */
double longitudeDeltaForMeters(double meters) {
    return meters / 6371000.0 * 180.0 / 3.14159265358979323846;
}

}  // namespace

TEST(DirectionalKernelMapperTest, AppliesDocumentedAngularRatiosAndNormalizes) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        polygon("east", {longitudeDeltaForMeters(1000.0), 0.0}),
        polygon("north", {0.0, longitudeDeltaForMeters(1000.0)}),
        polygon("west", {-longitudeDeltaForMeters(1000.0), 0.0})};
    const auto result = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, polygons);

    ASSERT_TRUE(result.ok());
    const auto& weights = result.value()->arrivalsOf("sensor", 1);
    ASSERT_EQ(weights.size(), 3U);
    //Equal distance and capacity cancel in ratios: east angle=1, north=e^-2=0.1353, west=e^-4=0.0183.
    expectNear(weights[1].weight / weights[0].weight, std::exp(-2.0), 1e-12, 0.0);
    expectNear(weights[2].weight / weights[0].weight, std::exp(-4.0), 1e-12, 0.0);

    const double sum = std::accumulate(
        weights.begin(), weights.end(), 0.0,
        [](double total, const WeightEntry& entry) { return total + entry.weight; });
    //Each raw weight is divided by their common sum, so normalized weights sum to 1.
    expectNear(sum, 1.0, 0.0, 1e-12);
    EXPECT_EQ(weights[0].polygonIndex, 0U);
    EXPECT_EQ(weights[1].polygonIndex, 1U);
    EXPECT_EQ(weights[2].polygonIndex, 2U);
}

TEST(DirectionalKernelMapperTest, DeparturesUseReversedHeading) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        polygon("east", {longitudeDeltaForMeters(1000.0), 0.0}),
        polygon("west", {-longitudeDeltaForMeters(1000.0), 0.0})};
    const auto result = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, polygons);

    ASSERT_TRUE(result.ok());
    const auto& departure = result.value()->departuresOf("sensor", 1);
    ASSERT_EQ(departure.size(), 2U);
    //Reversing 90 degrees gives 270 degrees, so the west polygon has the straight-ahead angular multiplier 1.
    EXPECT_GT(departure[1].weight, departure[0].weight);
    expectNear(departure[1].weight / departure[0].weight, std::exp(4.0), 1e-10, 0.0);
}

TEST(DirectionalKernelMapperTest, DropsOutOfRangePolygonsAndKeepsWeightsFinite) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        polygon("far", {longitudeDeltaForMeters(6000.0), 0.0})};
    const auto result = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, polygons);

    ASSERT_TRUE(result.ok());
    //The centroid is 6 km away, beyond R_max=5 km, so no raw mass remains.
    EXPECT_TRUE(result.value()->arrivalsOf("sensor", 1).empty());
    EXPECT_TRUE(result.value()->departuresOf("sensor", 1).empty());

    const std::vector<parkere::parking::ParkingPolygon> samePoint{
        polygon("same", {0.0, 0.0})};
    const auto atSensor = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, samePoint);
    ASSERT_TRUE(atSensor.ok());
    //At r=0 the undefined bearing uses k_angle=1, producing a finite normalized weight of 1.
    ASSERT_EQ(atSensor.value()->arrivalsOf("sensor", 1).size(), 1U);
    expectNear(atSensor.value()->arrivalsOf("sensor", 1).front().weight, 1.0, 0.0, 0.0);
}

TEST(DirectionalKernelMapperTest, EveryEmittedWeightIsFiniteAndNonnegative) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        polygon("east", {longitudeDeltaForMeters(1000.0), 0.0}),
        polygon("north", {0.0, longitudeDeltaForMeters(1500.0)}),
        polygon("out", {longitudeDeltaForMeters(6000.0), 0.0})};
    const auto result = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, polygons);

    ASSERT_TRUE(result.ok());
    //The fixed geometry exercises ahead, angled, and out-of-range values without randomness.
    for (const auto& entry : result.value()->arrivalsOf("sensor", 1)) {
        EXPECT_TRUE(std::isfinite(entry.weight));
        EXPECT_GE(entry.weight, 0.0);
    }
    for (const auto& entry : result.value()->departuresOf("sensor", 1)) {
        EXPECT_TRUE(std::isfinite(entry.weight));
        EXPECT_GE(entry.weight, 0.0);
    }
}

TEST(DirectionalKernelMapperTest, CapacityScalesUnnormalizedOdds) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    const std::vector<parkere::parking::ParkingPolygon> equalCapacity{
        polygon("first", {longitudeDeltaForMeters(1000.0), 0.0}),
        polygon("second", {longitudeDeltaForMeters(1000.0), 0.0})};
    const std::vector<parkere::parking::ParkingPolygon> doubledCapacity{
        polygon("first", {longitudeDeltaForMeters(1000.0), 0.0}, 2.0),
        polygon("second", {longitudeDeltaForMeters(1000.0), 0.0}, 1.0)};
    const auto equalResult = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, equalCapacity);
    const auto doubledResult = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, doubledCapacity);

    ASSERT_TRUE(equalResult.ok());
    ASSERT_TRUE(doubledResult.ok());
    const auto& equal = equalResult.value()->arrivalsOf("sensor", 1);
    const auto& doubled = doubledResult.value()->arrivalsOf("sensor", 1);
    //Equal raw weights have odds 1; doubling the first capacity doubles its raw weight and odds become 2.
    expectNear(equal[0].weight / equal[1].weight, 1.0, 1e-12, 0.0);
    expectNear(doubled[0].weight / doubled[1].weight, 2.0, 1e-12, 0.0);
}

TEST(DirectionalKernelMapperTest, UnknownCapacityUsesConfiguredFloor) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    auto unknownCapacity = polygon("unknown", {longitudeDeltaForMeters(1000.0), 0.0});
    unknownCapacity.capacity.reset();
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        unknownCapacity,
        polygon("known", {longitudeDeltaForMeters(1000.0), 0.0}, 2.0)};
    const auto result = DirectionalKernelMapper{
        DirectionalKernelConfig{.capacityFloor = 2.0}}.build(sensors, polygons);

    ASSERT_TRUE(result.ok());
    const auto& weights = result.value()->arrivalsOf("sensor", 1);
    ASSERT_EQ(weights.size(), 2U);
    expectNear(weights[0].weight, weights[1].weight, 1e-12, 0.0);
}

TEST(DirectionalKernelMapperTest, NonfiniteHeadingProducesZeroWeights) {
    const std::vector<traffic::DirectedSensor> sensors{
        sensor(std::numeric_limits<double>::quiet_NaN())};
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        polygon("near", {longitudeDeltaForMeters(1000.0), 0.0})};
    const auto result = DirectionalKernelMapper{DirectionalKernelConfig{}}.build(
        sensors, polygons);

    ASSERT_TRUE(result.ok());
    //The existing sensor type has no optional bearing; NaN represents unavailable bearing and yields no weight.
    EXPECT_TRUE(result.value()->arrivalsOf("sensor", 1).empty());
    EXPECT_TRUE(result.value()->departuresOf("sensor", 1).empty());
}

TEST(DirectionalKernelMapperTest, RejectsInvalidConfiguration) {
    const std::vector<traffic::DirectedSensor> sensors{sensor(90.0)};
    const std::vector<parkere::parking::ParkingPolygon> polygons{
        polygon("near", {longitudeDeltaForMeters(1000.0), 0.0})};
    DirectionalKernelConfig invalidConfigs[]{
        {.lengthScaleMeters = 0.0},
        {.angularSharpness = -1.0},
        {.maxRangeMeters = 0.0},
        {.minRawWeight = -1.0},
        {.capacityFloor = 0.0}};

    for (const auto& config : invalidConfigs) {
        const auto result = DirectionalKernelMapper{config}.build(sensors, polygons);

        ASSERT_FALSE(result.ok());
        ASSERT_NE(result.error(), nullptr);
        EXPECT_EQ(result.error()->code, common::Error::Code::InvalidArgument);
    }
}

}  // namespace parkere::math::attribution
