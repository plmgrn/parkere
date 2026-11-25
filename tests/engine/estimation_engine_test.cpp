#include "engine/estimation_engine.hpp"

#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "estimation/accumulating_estimator.hpp"
#include "test_helpers.hpp"
#include "traffic/rate_to_count_normalizer.hpp"

namespace parkere::math::engine {
namespace {

using namespace std::chrono;
using FlowKey = attribution::SensorPolygonWeights::SensorKey;

/** Provides a fixed zero baseline for hand-computable engine scenarios. */
class ZeroBaseline final : public baseline::IBaselineModel {
public:
    /**
     * Returns zero resident change for every polygon and time bin.
     * @param polygon Polygon being estimated.
     * @param bin Current time bin.
     * @param dayType Current profile day type.
     * @return A zero Gaussian.
     */
    [[nodiscard]] common::Result<stats::Gaussian> residentChange(
        const parkere::parking::ParkingPolygon& polygon,
        timebase::TimeBin bin,
        timebase::DayType dayType) const override {
        (void)polygon;
        (void)bin;
        (void)dayType;
        return stats::Gaussian{0.0, 0.0};
    }
};

/** Creates the common fixed start time used by engine test bins. */
sys_seconds testStart() {
    return sys_seconds{sys_days{year{2024} / January / 8}};
}

/** Creates one fixed-width input bin at the requested offset from test start. */
timebase::TimeBin testBin(minutes offset = minutes{0}) {
    return {testStart() + offset, minutes{5}};
}

/** Creates a parking polygon with deterministic identity and capacity. */
parkere::parking::ParkingPolygon polygon(const std::string& id) {
    return {id, {0.0, 0.0}, 100.0, {}};
}

/** Creates an expected-flow weight table from arrival and departure entries. */
attribution::SensorPolygonWeights weights(
    attribution::SensorPolygonWeights::WeightMap arrivals,
    attribution::SensorPolygonWeights::WeightMap departures = {}) {
    return {std::move(arrivals), std::move(departures)};
}

/** Creates an engine with real normalizer, estimator, zero baseline, and injected store. */
common::Result<EstimationEngine> createEngine(
    attribution::SensorPolygonWeights sensorWeights,
    std::vector<parkere::parking::ParkingPolygon> polygons,
    std::shared_ptr<ILastGoodFlowStore> store,
    ImputationPolicy policy = {}) {
    return EstimationEngine::create(
        std::make_shared<traffic::RateToCountNormalizer>(),
        std::make_shared<ZeroBaseline>(),
        std::make_shared<estimation::AccumulatingEstimator>(),
        std::move(sensorWeights),
        std::move(polygons),
        EngineConfig{},
        std::move(store),
        policy);
}

/** Creates one raw rate observation for the expected sensor direction. */
traffic::RawFlowObservation flow(
    timebase::TimeBin bin,
    double rate,
    traffic::DataQuality quality = traffic::DataQuality::Ok,
    std::string sensorId = "sensor") {
    return {
        std::move(sensorId),
        1,
        bin,
        common::RateVehPerHour{rate},
        quality};
}

/** Reports whether every numeric estimate field is finite. */
bool allFinite(const estimation::PolygonEstimate& estimate) {
    const stats::Gaussian values[]{
        estimate.arrivals,
        estimate.departures,
        estimate.cumulativeNet,
        estimate.parkedDemand,
        estimate.freeSpaces};
    for (const auto& value : values) {
        if (!std::isfinite(value.mean) || !std::isfinite(value.variance)) {
            return false;
        }
    }

    return std::isfinite(estimate.provenance.imputedShare);
}

}  // namespace

TEST(EstimationEngineTest, DistributesOneFlowByConfiguredWeights) {
    const FlowKey key{"sensor", 1};
    attribution::SensorPolygonWeights::WeightMap arrivalWeights{
        {key, {{0U, 0.75}, {1U, 0.25}}}};
    const auto created = createEngine(
        weights(std::move(arrivalWeights)),
        {polygon("first"), polygon("second")},
        std::make_shared<InMemoryLastGoodFlowStore>());
    ASSERT_TRUE(created.ok());
    const auto result = created.value()->step(
        {testBin(), timebase::DayType::Weekday, {flow(testBin(), 60.0)}},
        EngineState::zeroFor({polygon("first"), polygon("second")}));

    ASSERT_TRUE(result.ok());
    //60 vehicles/hour for 5 minutes is 5 vehicles; polygon means are 5*0.75=3.75 and 5*0.25=1.25.
    expectNear(result.value()->estimates[0].arrivals.mean, 3.75, 0.0, 1e-12);
    expectNear(result.value()->estimates[1].arrivals.mean, 1.25, 0.0, 1e-12);
    //Poisson variance 5 scales by squared weights: 5*0.75^2=2.8125 and 5*0.25^2=0.3125.
    expectNear(result.value()->estimates[0].arrivals.variance, 2.8125, 0.0, 1e-12);
    expectNear(result.value()->estimates[1].arrivals.variance, 0.3125, 0.0, 1e-12);
}

TEST(EstimationEngineTest, UsesGoodObservationAndZeroImputedShare) {
    const auto created = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>());
    ASSERT_TRUE(created.ok());
    const auto result = created.value()->step(
        {testBin(), timebase::DayType::Weekday, {flow(testBin(), 60.0)}},
        EngineState::zeroFor({polygon("p")}));

    ASSERT_TRUE(result.ok());
    //60 vehicles/hour * 5/60 hour = 5; a good observation is used without inflation.
    expectNear(result.value()->estimates[0].arrivals.mean, 5.0, 0.0, 1e-12);
    expectNear(result.value()->estimates[0].arrivals.variance, 5.0, 0.0, 1e-12);
    expectNear(result.value()->estimates[0].provenance.imputedShare, 0.0, 0.0, 0.0);
}

TEST(EstimationEngineTest, UsesProfilesWithoutRecordingThemAsFreshObservations) {
    const auto store = std::make_shared<InMemoryLastGoodFlowStore>();
    const auto created = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        store);
    ASSERT_TRUE(created.ok());
    const auto result = created.value()->step(
        {testBin(), timebase::DayType::Weekday,
         {flow(testBin(), 60.0, traffic::DataQuality::Profile)}},
        EngineState::zeroFor({polygon("p")}));

    ASSERT_TRUE(result.ok());
    expectNear(result.value()->estimates[0].arrivals.mean, 5.0, 0.0, 1e-12);
    expectNear(result.value()->estimates[0].provenance.profileShare, 1.0, 0.0, 0.0);
    expectNear(result.value()->estimates[0].provenance.imputedShare, 0.0, 0.0, 0.0);
    EXPECT_FALSE(store->lastGood({"sensor", 1}).has_value());

    const auto next = created.value()->step(
        {testBin(minutes{5}), timebase::DayType::Weekday, {}}, result.value()->state);
    ASSERT_TRUE(next.ok());
    expectNear(next.value()->estimates[0].arrivals.mean, 0.0, 0.0, 0.0);
    expectNear(next.value()->estimates[0].provenance.profileShare, 0.0, 0.0, 0.0);
    expectNear(next.value()->estimates[0].provenance.imputedShare, 1.0, 0.0, 0.0);
}

TEST(EstimationEngineTest, ReportsMixedProfileAndMeasuredSharesAndRejectsInvalidProfiles) {
    const auto created = createEngine(
        weights({{{"profile", 1}, {{0U, 0.25}}}, {{"measured", 1}, {{0U, 0.75}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>());
    ASSERT_TRUE(created.ok());
    const auto initial = EngineState::zeroFor({polygon("p")});
    const auto result = created.value()->step(
        {testBin(), timebase::DayType::Weekday,
         {flow(testBin(), 60.0, traffic::DataQuality::Profile, "profile"),
          flow(testBin(), 60.0, traffic::DataQuality::Ok, "measured")}},
        initial);
    ASSERT_TRUE(result.ok());
    expectNear(result.value()->estimates[0].arrivals.mean, 5.0, 0.0, 1e-12);
    expectNear(result.value()->estimates[0].provenance.profileShare, 0.25, 0.0, 1e-12);
    expectNear(result.value()->estimates[0].provenance.imputedShare, 0.0, 0.0, 0.0);

    const auto invalid = created.value()->step(
        {testBin(), timebase::DayType::Weekday,
         {flow(testBin(), -1.0, traffic::DataQuality::Profile, "profile")}},
        initial);
    ASSERT_FALSE(invalid.ok());
    EXPECT_EQ(invalid.error()->code, common::Error::Code::InvalidArgument);
}

TEST(EstimationEngineTest, CarriesFaultyFlowAndInflatesItsVariance) {
    const auto store = std::make_shared<InMemoryLastGoodFlowStore>();
    const auto created = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        store);
    ASSERT_TRUE(created.ok());
    const auto first = created.value()->step(
        {testBin(), timebase::DayType::Weekday, {flow(testBin(), 60.0)}},
        EngineState::zeroFor({polygon("p")}));
    ASSERT_TRUE(first.ok());
    const auto secondBin = testBin(minutes{5});
    const auto second = created.value()->step(
        {secondBin, timebase::DayType::Weekday,
         {flow(secondBin, 999.0, traffic::DataQuality::Faulty)}},
        first.value()->state);

    ASSERT_TRUE(second.ok());
    //The last good count is 5; carried mean stays 5 and variance is the last-good 5 multiplied by 4 = 20.
    expectNear(second.value()->estimates[0].arrivals.mean, 5.0, 0.0, 1e-12);
    expectNear(second.value()->estimates[0].arrivals.variance, 20.0, 0.0, 1e-12);
    expectNear(second.value()->estimates[0].provenance.imputedShare, 1.0, 0.0, 0.0);
}

TEST(EstimationEngineTest, DropsMissingFlowOlderThanPolicyAndCountsItsWeightAsImputed) {
    const auto created = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>(),
        {.maxCarryBins = 1, .varianceInflation = 4.0});
    ASSERT_TRUE(created.ok());
    const auto first = created.value()->step(
        {testBin(), timebase::DayType::Weekday, {flow(testBin(), 60.0)}},
        EngineState::zeroFor({polygon("p")}));
    ASSERT_TRUE(first.ok());
    const auto oldBin = testBin(minutes{10});
    const auto second = created.value()->step(
        {oldBin, timebase::DayType::Weekday, {}},
        first.value()->state);

    ASSERT_TRUE(second.ok());
    //At age two bins > maxCarryBins=1, so this missing flow contributes 0 and leaves prior state 5 unchanged.
    expectNear(second.value()->estimates[0].arrivals.mean, 0.0, 0.0, 0.0);
    expectNear(second.value()->estimates[0].cumulativeNet.mean, 5.0, 0.0, 1e-12);
    //The single expected flow's entire weight is carried or dropped, so imputedShare is 1/1=1.
    expectNear(second.value()->estimates[0].provenance.imputedShare, 1.0, 0.0, 0.0);
}

TEST(EstimationEngineTest, ComputesDroppedFlowShareFromAllExpectedWeights) {
    attribution::SensorPolygonWeights::WeightMap arrivalWeights{
        {{"dropped", 1}, {{0U, 0.25}}},
        {{"good", 1}, {{0U, 0.75}}}};
    const auto created = createEngine(
        weights(std::move(arrivalWeights)),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>());
    ASSERT_TRUE(created.ok());
    const auto result = created.value()->step(
        {testBin(), timebase::DayType::Weekday, {flow(testBin(), 60.0, traffic::DataQuality::Ok, "good")}},
        EngineState::zeroFor({polygon("p")}));

    ASSERT_TRUE(result.ok());
    //Only the good flow contributes: its count 5 times weight 0.75 gives 3.75.
    expectNear(result.value()->estimates[0].arrivals.mean, 3.75, 0.0, 1e-12);
    //Dropped flow weight is 0.25 of total expected weight 0.25+0.75, so share is exactly 0.25.
    expectNear(result.value()->estimates[0].provenance.imputedShare, 0.25, 0.0, 0.0);
}

TEST(EstimationEngineTest, NoObservationsLeaveStateFiniteAndDeterministic) {
    const auto created = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>());
    ASSERT_TRUE(created.ok());
    const EngineState initial = EngineState::zeroFor({polygon("p")});
    const StepInput input{testBin(), timebase::DayType::Weekday, {}};
    const auto first = created.value()->step(input, initial);
    const auto second = created.value()->step(input, initial);

    ASSERT_TRUE(first.ok());
    ASSERT_TRUE(second.ok());
    //With no last-good sample, all flows drop and zero arrivals/departures preserve the zero state.
    expectNear(first.value()->estimates[0].cumulativeNet.mean, 0.0, 0.0, 0.0);
    expectNear(first.value()->estimates[0].arrivals.mean, 0.0, 0.0, 0.0);
    //All expected weight is dropped, so its imputed share is 1; repeating the same input produces the same output.
    expectNear(first.value()->estimates[0].provenance.imputedShare, 1.0, 0.0, 0.0);
    expectNear(
        second.value()->estimates[0].cumulativeNet.mean,
        first.value()->estimates[0].cumulativeNet.mean,
        0.0,
        0.0);
    EXPECT_TRUE(allFinite(first.value()->estimates[0]));
    EXPECT_TRUE(allFinite(second.value()->estimates[0]));
}

TEST(EstimationEngineTest, FixedInputsProduceFiniteOutputsAcrossGoodFaultyAndMissingBins) {
    const auto created = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>());
    ASSERT_TRUE(created.ok());
    const auto firstBin = testBin();
    const auto secondBin = testBin(minutes{5});
    const auto thirdBin = testBin(minutes{10});
    const StepInput inputs[]{
        {firstBin, timebase::DayType::Weekday, {flow(firstBin, 60.0)}},
        {secondBin, timebase::DayType::Weekday,
         {flow(secondBin, 0.0, traffic::DataQuality::Faulty)}},
        {thirdBin, timebase::DayType::Weekday, {}}};
    EngineState state = EngineState::zeroFor({polygon("p")});

    //The fixed sequence exercises good, carried, and missing observations; each completed estimate must stay finite.
    for (const auto& input : inputs) {
        const auto result = created.value()->step(input, state);
        ASSERT_TRUE(result.ok());
        ASSERT_EQ(result.value()->estimates.size(), 1U);
        EXPECT_TRUE(allFinite(result.value()->estimates[0]));
        state = result.value()->state;
    }
}

TEST(EstimationEngineTest, RejectsInvalidImputationPolicy) {
    const auto badCarry = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>(),
        {.maxCarryBins = -1, .varianceInflation = 4.0});
    const auto badInflation = createEngine(
        weights({{{"sensor", 1}, {{0U, 1.0}}}}),
        {polygon("p")},
        std::make_shared<InMemoryLastGoodFlowStore>(),
        {.maxCarryBins = 3, .varianceInflation = 0.5});

    //Negative carry age and variance multiplier below one violate the construction policy.
    ASSERT_FALSE(badCarry.ok());
    EXPECT_EQ(badCarry.error()->code, common::Error::Code::InvalidArgument);
    ASSERT_FALSE(badInflation.ok());
    EXPECT_EQ(badInflation.error()->code, common::Error::Code::InvalidArgument);
}

}  // namespace parkere::math::engine
