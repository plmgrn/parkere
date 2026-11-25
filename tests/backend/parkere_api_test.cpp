#include "backend/api/parkere_api.hpp"
#include "backend/app/estimate_projector.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/history/in_memory_estimate_history.hpp"
#include "backend/historical/historical_replay.hpp"
#include "backend/ports/i_clock.hpp"
#include "backend/ports/i_day_context_provider.hpp"
#include "backend/ports/i_flow_source.hpp"
#include "backend/ports/i_polygon_source.hpp"
#include "backend/ports/i_sensor_catalog.hpp"
#include "demo/DemoTrafficSource.h"

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "math/attribution/directional_kernel_config.hpp"
#include "math/attribution/directional_kernel_mapper.hpp"

namespace parkere::backend {
namespace {

using namespace std::chrono;

class TestPolygonSource final : public IPolygonSource {
public:
    Result<std::vector<ParkingPolygon>> fetchPolygons() override {
        if (fail)
            return Error{Error::Code::MissingData, "test polygon source failure"};
        return std::vector<ParkingPolygon>{{"area-1", {23.76, 61.50}, 100.0, {}, {}}};
    }

    bool fail{false};
};

class TestSensorCatalog final : public ISensorCatalog {
public:
    Result<std::vector<DirectedSensor>> fetchSensors() override {
        if (fail)
            return Error{Error::Code::MissingData, "test sensor catalog failure"};
        return std::vector<DirectedSensor>{
            {"sensor-1", 1, {23.755, 61.50}, parkere::math::common::Degrees{0.0}},
            {"sensor-1", 2, {23.755, 61.50}, parkere::math::common::Degrees{180.0}},
            {"sensor-2", 1, {23.765, 61.50}, parkere::math::common::Degrees{0.0}}};
    }

    bool fail{false};
};

class TestFlowSource final : public IFlowSource {
public:
    Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) override {
        return std::vector<RawFlowObservation>{
            {"sensor-1", 1, bin, parkere::math::common::RateVehPerHour{20.0},
             parkere::math::traffic::DataQuality::Ok},
            {"sensor-1", 2, bin, parkere::math::common::RateVehPerHour{30.0},
             parkere::math::traffic::DataQuality::Ok},
            {"sensor-2", 1, bin, parkere::math::common::RateVehPerHour{900.0},
             parkere::math::traffic::DataQuality::Faulty}};
    }
};

class TestDayContext final : public IDayContextProvider {
public:
    Result<DayType> dayTypeFor(const TimeBin&) override {
        return DayType::Weekday;
    }
};

class TestClock final : public IClock {
public:
    TimePoint now() const override {
        return current;
    }

    TimePoint current{sys_days{year{2026} / November / 17} + hours{10} + minutes{2}};
};

class TestHistoricalTrafficSource final : public IHistoricalTrafficSource {
public:
    std::string_view timeZone() const override { return "Europe/Helsinki"; }

    Result<std::vector<HistoricalTrafficProfile>> lookup(
        int year, int localMinute, HistoricalYearPolicy policy) const override {
        if (year != 2024 || localMinute != 840 || policy != HistoricalYearPolicy::SameYear)
            return Error{Error::Code::MissingData, "test historical data missing"};
        return std::vector<HistoricalTrafficProfile>{
            {"test", "representative profile", "station", "Station", 1, 2024,
             840, 60, 120.0, std::nullopt}};
    }
};

struct TestApplication {
    TestPolygonSource polygons;
    TestSensorCatalog sensors;
    TestFlowSource flows;
    TestDayContext dayContext;
    TestClock clock;
    TestHistoricalTrafficSource historicalTraffic;
    parkere::math::attribution::DirectionalKernelMapper mapper{
        parkere::math::attribution::DirectionalKernelConfig{}};
    WeightsProvider weights{mapper};
    InMemoryEstimateHistory history{576};
    OccupancyEstimationService service{
        {polygons, sensors, flows, dayContext, clock, historicalTraffic},
        std::move(weights),
        StepInputAssembler{},
        EstimateProjector{},
        history,
        EngineConfig{minutes{5}, hours{4}}};
    ParkereAPI api{history, service, ScoreLevelPolicy{}};
};

TEST(OccupancyEstimationService, forwardsHistoricalLookupWithoutChangingLiveState) {
    TestApplication application;
    ASSERT_TRUE(application.service.initialize().ok());
    ASSERT_TRUE(application.service.onTick().ok());
    const auto before = application.history.latest();
    ASSERT_TRUE(before.has_value());

    const auto result = application.service.historicalTraffic(
        2024, 840, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().year, 2024);
    EXPECT_EQ(result.value()->front().vehiclesPerHour, 120.0);
    const auto after = application.history.latest();
    ASSERT_TRUE(after.has_value());
    EXPECT_EQ(after->bin.start, before->bin.start);
    ASSERT_TRUE(application.service.status().lastProcessedBin.has_value());
    EXPECT_EQ(application.service.status().lastProcessedBin->start, before->bin.start);

    const auto missing = application.service.historicalTraffic(
        2023, 840, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(missing.ok());
    EXPECT_EQ(missing.error()->message, "test historical data missing");
}

TEST(EstimateProjector, preservesProfileShareSeparatelyFromImputation) {
    const ParkingPolygon polygon{"area-1", {23.76, 61.50}, 100.0, {}, {}};
    PolygonEstimate estimate{};
    estimate.polygonId = polygon.id;
    estimate.bin = {sys_seconds{sys_days{year{2024} / January / 8}}, minutes{5}};
    estimate.parkedDemand = {20.0, 1.0};
    estimate.provenance = {1, 0.0, "test", 0.75};
    const auto snapshot = EstimateProjector{}.project({estimate}, {polygon});
    ASSERT_EQ(snapshot.polygons.size(), 1U);
    EXPECT_DOUBLE_EQ(snapshot.polygons.front().profileShare, 0.75);
    EXPECT_FALSE(snapshot.polygons.front().imputed);
}

TEST(HistoricalReplay, doesNotAffectSubsequentLiveUpdates) {
    TestApplication browsing;
    TestApplication control;
    ASSERT_TRUE(browsing.service.initialize().ok());
    ASSERT_TRUE(control.service.initialize().ok());
    ASSERT_TRUE(browsing.service.onTick().ok());
    ASSERT_TRUE(control.service.onTick().ok());

    const auto start = sys_seconds{sys_days{year{2024} / June / 15} + hours{4}};
    const TimeBin bin{start, minutes{5}};
    const ParkingPolygon polygon{"past", {23.76, 61.50}, 100.0, {}, {}};
    const SensorPolygonWeights weights{{{{"sensor-1", 1}, {{0U, 1.0}}}}, {}};
    const StepInput input{
        bin, DayType::Weekday,
        {{"sensor-1", 1, bin, parkere::math::common::RateVehPerHour{120.0},
          parkere::math::traffic::DataQuality::Profile}}};
    ASSERT_TRUE(replayHistorical({input}, {polygon}, weights, EngineConfig{}).ok());

    browsing.clock.current += minutes{5};
    control.clock.current += minutes{5};
    ASSERT_TRUE(browsing.service.onTick().ok());
    ASSERT_TRUE(control.service.onTick().ok());
    const auto actual = browsing.history.latest();
    const auto expected = control.history.latest();
    ASSERT_TRUE(actual.has_value());
    ASSERT_TRUE(expected.has_value());
    ASSERT_EQ(actual->polygons.size(), 1U);
    ASSERT_EQ(expected->polygons.size(), 1U);
    EXPECT_EQ(actual->bin.start, expected->bin.start);
    EXPECT_DOUBLE_EQ(actual->polygons.front().demandMean, expected->polygons.front().demandMean);
    EXPECT_DOUBLE_EQ(actual->polygons.front().demandVariance, expected->polygons.front().demandVariance);
    EXPECT_EQ(actual->polygons.front().score, expected->polygons.front().score);
}

DataStatus awaitUpdate(ParkereAPI& api) {
    struct WaitState {
        std::mutex mutex;
        std::condition_variable condition;
        bool completed{false};
        DataStatus result;
    };
    const auto state = std::make_shared<WaitState>();
    api.addUpdateListener([state](const DataStatus& status) {
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->result = status;
            state->completed = true;
        }
        state->condition.notify_one();
    });

    api.requestUpdate();
    std::unique_lock<std::mutex> lock(state->mutex);
    const bool notified = state->condition.wait_for(
        lock, seconds{5}, [&] { return state->completed; });
    EXPECT_TRUE(notified);
    return state->result;
}

TEST(ParkereAPI, reportsInitializationFailureToListeners) {
    TestApplication application;
    application.polygons.fail = true;

    const DataStatus status = awaitUpdate(application.api);

    EXPECT_FALSE(status.ok);
    EXPECT_NE(status.message.find("test polygon source failure"), std::string::npos);
    EXPECT_TRUE(application.api.parkingAreas().empty());
}

TEST(ParkereAPI, servesLoadedAreasWhenSensorCatalogFails) {
    TestApplication application;
    application.sensors.fail = true;

    const DataStatus status = awaitUpdate(application.api);

    EXPECT_FALSE(status.ok);
    EXPECT_NE(status.message.find("test sensor catalog failure"), std::string::npos);
    const auto areas = application.api.parkingAreas();
    ASSERT_EQ(areas.size(), 1U);
    EXPECT_EQ(areas.front().polygon.id, "area-1");
}

TEST(ParkereAPI, initializesEstimationAndServesLoadedAreas) {
    TestApplication application;

    const DataStatus status = awaitUpdate(application.api);

    ASSERT_TRUE(status.ok) << status.message;
    const auto areas = application.api.parkingAreas();
    ASSERT_EQ(areas.size(), 1U);
    EXPECT_EQ(areas.front().polygon.id, "area-1");

    const auto latest = application.history.latest();
    ASSERT_TRUE(latest.has_value());
    EXPECT_TRUE(application.api.estimateFor("area-1", latest->bin.start).has_value());
    const auto stations = application.api.trafficStations(latest->bin.start);
    ASSERT_EQ(stations.size(), 1U);
    EXPECT_EQ(stations.front().id, "sensor-1");
    EXPECT_EQ(stations.front().volume, 50);

    const auto profile = application.api.dailyProfile("area-1", latest->bin.start);
    ASSERT_EQ(profile.hours.size(), 1U);
    EXPECT_EQ(profile.hours.front().hour, 9);
    EXPECT_EQ(profile.hours.front().trafficVolume, 100);
}

TEST(DemoTrafficSource, feedsTheRealEstimationAndApiPath) {
    class DemoPolygonSource final : public IPolygonSource {
    public:
        Result<std::vector<ParkingPolygon>> fetchPolygons() override {
            return std::vector<ParkingPolygon>{
                {"north", {23.76, 61.505}, 100.0, {}, {}},
                {"south", {23.76, 61.495}, 100.0, {}, {}}};
        }
    } polygons;
    TestApplication application;
    DemoTrafficSource demo{application.sensors};
    OccupancyEstimationService service{
        {polygons, demo, demo, application.dayContext,
         application.clock, application.historicalTraffic},
        WeightsProvider{application.mapper}, StepInputAssembler{}, EstimateProjector{},
        application.history, EngineConfig{minutes{5}, hours{4}}};
    ParkereAPI api{application.history, service, ScoreLevelPolicy{}};

    const DataStatus status = awaitUpdate(api);
    ASSERT_TRUE(status.ok) << status.message;
    const auto snapshot = application.history.latest();
    ASSERT_TRUE(snapshot.has_value());
    ASSERT_EQ(snapshot->traffic.size(), 3U);
    EXPECT_EQ(service.status().localFreshTrafficReadings, 3U);
    EXPECT_EQ(service.status().areasUsingFreshTraffic, 2U);
    ASSERT_EQ(snapshot->polygons.size(), 2U);
    EXPECT_GT(snapshot->polygons.front().trafficVolume, 100.0);
    const auto estimate = api.estimateFor("north", snapshot->bin.start);
    ASSERT_TRUE(estimate.has_value());
    EXPECT_GT(estimate->score, 0);
    const auto stations = api.trafficStations(snapshot->bin.start);
    ASSERT_EQ(stations.size(), 2U);
    EXPECT_EQ(stations.front().volume, 1400);
}

TEST(DemoTrafficSource, reportsMissingSensorMetadata) {
    TestSensorCatalog catalog;
    DemoTrafficSource demo{catalog};
    const TimeBin bin{sys_seconds{}, minutes{5}};
    EXPECT_FALSE(demo.fetchBin(bin).ok());
    catalog.fail = true;
    const auto sensors = demo.fetchSensors();
    ASSERT_FALSE(sensors.ok());
    EXPECT_EQ(sensors.error()->message, "test sensor catalog failure");
}

TEST(ParkereAPI, doesNotUseLatestSnapshotAsAnOlderHistoricalEstimate) {
    TestApplication application;
    const auto currentHour = floor<hours>(std::chrono::system_clock::now());
    BinSnapshot snapshot;
    snapshot.bin = {time_point_cast<seconds>(currentHour + minutes{10}), minutes{5}};
    snapshot.polygons.push_back({"area-1", 50.0, 50.0, 1.0, false, 0.0});
    application.history.append(snapshot);

    EXPECT_FALSE(application.api.estimateFor("area-1", currentHour - hours{1}).has_value());
    const auto current = application.api.estimateFor("area-1", currentHour);
    ASSERT_TRUE(current.has_value());
    EXPECT_EQ(current->sourceTime, snapshot.bin.end());
    EXPECT_TRUE(application.api.estimateFor("area-1", currentHour + hours{1}).has_value());
}

} // namespace
} // namespace parkere::backend
