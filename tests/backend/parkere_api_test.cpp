#include "backend/api/city_parkere_api.hpp"
#include "backend/api/parkere_api.hpp"
#include "backend/app/estimate_projector.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/history/in_memory_estimate_history.hpp"
#include "backend/ports/i_clock.hpp"
#include "backend/ports/i_day_context_provider.hpp"
#include "backend/ports/i_flow_source.hpp"
#include "backend/ports/i_polygon_source.hpp"
#include "backend/ports/i_sensor_catalog.hpp"
#include "logger.hpp"
#include "time_utils.hpp"

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "math/attribution/directional_kernel_config.hpp"
#include "math/attribution/directional_kernel_mapper.hpp"

namespace parkere::backend {
namespace {

using namespace std::chrono;

class TestLogger final : public parkere::common::ILogger {
public:
    void log(parkere::common::LogLevel, std::string_view) override {}
};

static_assert(std::is_constructible_v<CityParkereAPI,
    CityParkereAPI::HelsinkiApi, CityParkereAPI::TampereApi,
    parkere::common::ILogger&>);
static_assert(!std::is_constructible_v<CityParkereAPI,
    CityParkereAPI::TampereApi, CityParkereAPI::HelsinkiApi,
    parkere::common::ILogger&>);
static_assert(!std::is_convertible_v<IParkereAPI&, CityParkereAPI::HelsinkiApi>);
static_assert(!std::is_convertible_v<IParkereAPI&, CityParkereAPI::TampereApi>);

class TestCityApi final : public IParkereAPI {
public:
    explicit TestCityApi(std::string city) : city_(std::move(city)) {}

    std::vector<ParkingArea> parkingAreas() const override { return {}; }
    std::vector<ParkingFacility> parkingFacilities() const override { return {}; }
    std::vector<TrafficStation> trafficStations(::TimePoint) const override {
        return {{city_, {}, {}, 0}};
    }
    std::optional<OccupancyEstimate> estimateFor(
        const ::ParkingAreaId&, ::TimePoint) const override {
        return std::nullopt;
    }
    DailyProfile dailyProfile(const ::ParkingAreaId&, ::TimePoint) const override { return {}; }
    void requestUpdate() override { listener_({true, city_, true}); }
    void addUpdateListener(UpdateListener listener) override { listener_ = std::move(listener); }

private:
    std::string city_;
    UpdateListener listener_;
};

TEST(CityParkereAPI, routesDataAndUpdatesToSelectedCity) {
    TestCityApi helsinki{"Helsinki"};
    TestCityApi tampere{"Tampere"};
    TestLogger logger;
    CityParkereAPI api{CityParkereAPI::HelsinkiApi{helsinki},
                       CityParkereAPI::TampereApi{tampere}, logger};
    std::string updatedCity;
    api.addUpdateListener([&](const DataStatus& status) { updatedCity = status.message; });

    const auto helsinkiStations = api.trafficStations({});
    ASSERT_EQ(helsinkiStations.size(), 1U);
    EXPECT_EQ(helsinkiStations.front().id, "Helsinki");
    api.requestUpdate();
    EXPECT_EQ(updatedCity, "Helsinki");

    api.setCity(City::Tampere);
    const auto tampereStations = api.trafficStations({});
    ASSERT_EQ(tampereStations.size(), 1U);
    EXPECT_EQ(tampereStations.front().id, "Tampere");
    api.requestUpdate();
    EXPECT_EQ(updatedCity, "Tampere");

    api.setCity(City::Helsinki);
    api.requestUpdate();
    EXPECT_EQ(updatedCity, "Helsinki");
}

TEST(CityParkereAPI, ignoresUpdatesFromInactiveCity) {
    TestCityApi helsinki{"Helsinki"};
    TestCityApi tampere{"Tampere"};
    TestLogger logger;
    CityParkereAPI api{CityParkereAPI::HelsinkiApi{helsinki},
                       CityParkereAPI::TampereApi{tampere}, logger};
    std::string updatedCity;
    api.addUpdateListener([&](const DataStatus& status) { updatedCity = status.message; });

    api.setCity(City::Tampere);
    helsinki.requestUpdate();
    EXPECT_TRUE(updatedCity.empty());
    tampere.requestUpdate();
    EXPECT_EQ(updatedCity, "Tampere");
}

class TestPolygonSource final : public IPolygonSource {
public:
    Result<std::vector<ParkingAreaData>> fetchAreas() override {
        if (fail)
            return Error{Error::Code::MissingData, "test polygon source failure"};
        ParkingAreaData area;
        area.name = "Area 1";
        area.polygon = {
            parkere::parking::ParkingAreaId{"area-1"}, {23.76, 61.50}, 100.0, {}, {}};
        parkere::parking::ParkingRestrictions restrictions;
        restrictions.paidWeekdays = "8-18";
        area.restrictions = std::move(restrictions);
        return std::vector<ParkingAreaData>{std::move(area)};
    }

    bool fail{false};
};

class TestSensorCatalog final : public ISensorCatalog {
public:
    Result<std::vector<DirectedSensor>> fetchSensors() override {
        if (fail)
            return Error{Error::Code::MissingData, "test sensor catalog failure"};
        return std::vector<DirectedSensor>{
            {"sensor-1", 1, {23.755, 61.50}, parkere::common::Degrees{0.0}},
            {"sensor-1", 2, {23.755, 61.50}, parkere::common::Degrees{180.0}},
            {"sensor-2", 1, {23.765, 61.50}, parkere::common::Degrees{0.0}}};
    }

    bool fail{false};
};

class TestFlowSource final : public IFlowSource {
public:
    Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) override {
        return std::vector<RawFlowObservation>{
            {"sensor-1", 1, bin, parkere::common::RateVehPerHour{20.0},
             parkere::traffic::DataQuality::Ok},
            {"sensor-1", 2, bin, parkere::common::RateVehPerHour{30.0},
             parkere::traffic::DataQuality::Ok},
            {"sensor-2", 1, bin, parkere::common::RateVehPerHour{900.0},
             parkere::traffic::DataQuality::Faulty}};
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
        return sys_seconds{sys_days{year{2026} / November / 17} + hours{10} + minutes{2}};
    }
};

struct TestApplication {
    TestPolygonSource polygons;
    TestSensorCatalog sensors;
    TestFlowSource flows;
    TestDayContext dayContext;
    TestClock clock;
    parkere::math::attribution::DirectionalKernelMapper mapper{
        parkere::math::attribution::DirectionalKernelConfig{}};
    WeightsProvider weights{mapper};
    InMemoryEstimateHistory history{576};
    TestLogger logger;
    OccupancyEstimationService service{
        {polygons, sensors, flows, dayContext, clock},
        std::move(weights),
        StepInputAssembler{},
        EstimateProjector{},
        history,
        parkere::math::engine::EngineConfig{minutes{5}, hours{4}}};
    ParkereAPI api{history, service, ScoreLevelPolicy{}, logger};
};

TEST(ParkereAPI, preservesSubsecondHistoryLookupBeforeEpoch) {
    TestApplication application;
    application.history.append({{sys_seconds{seconds{-1}}, seconds{1}},
                                {{parkere::parking::ParkingAreaId{"area-1"}, 25.0, false, 0.0}}, {}});
    application.history.append({{sys_seconds{seconds{0}}, seconds{1}},
                                {{parkere::parking::ParkingAreaId{"area-1"}, 75.0, false, 0.0}}, {}});

    const ::TimePoint time{milliseconds{-500}};
    const auto estimate = application.api.estimateFor(
        parkere::parking::ParkingAreaId{"area-1"}, time);
    ASSERT_TRUE(estimate);
    EXPECT_EQ(estimate->score, 25);
    ASSERT_TRUE(estimate->sourceTime);
    EXPECT_EQ(*estimate->sourceTime, sys_seconds{seconds{0}});

    const auto snapshots = application.history.range(
        ::TimePoint{milliseconds{-500}}, ::TimePoint{milliseconds{0}});
    ASSERT_EQ(snapshots.size(), 1U);
    EXPECT_EQ(snapshots.front().bin.start, sys_seconds{seconds{-1}});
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

TEST(ParkereAPI, doesNotExposeAreasWhenInitializationFailsBeforeCommit) {
    TestApplication application;
    application.sensors.fail = true;

    const DataStatus status = awaitUpdate(application.api);

    EXPECT_FALSE(status.ok);
    EXPECT_FALSE(status.parkingDataUpdated);
    EXPECT_NE(status.message.find("test sensor catalog failure"), std::string::npos);
    EXPECT_TRUE(application.api.parkingAreas().empty());
}

TEST(ParkereAPI, initializesEstimationAndServesLoadedAreas) {
    TestApplication application;

    const DataStatus status = awaitUpdate(application.api);

    ASSERT_TRUE(status.ok) << status.message;
    const auto areas = application.api.parkingAreas();
    ASSERT_EQ(areas.size(), 1U);
    EXPECT_EQ(areas.front().data.polygon.id.value(), "area-1");
    EXPECT_EQ(areas.front().data.name, "Area 1");

    const auto latest = application.history.latest();
    ASSERT_TRUE(latest.has_value());
    EXPECT_TRUE(application.api.estimateFor(
        parkere::parking::ParkingAreaId{"area-1"}, latest->bin.start).has_value());
    const auto stations = application.api.trafficStations(latest->bin.start);
    ASSERT_EQ(stations.size(), 1U);
    EXPECT_EQ(stations.front().id, "sensor-1");
    EXPECT_EQ(stations.front().volume, 50);

    const auto profile = application.api.dailyProfile(
        parkere::parking::ParkingAreaId{"area-1"}, latest->bin.start);
    ASSERT_EQ(profile.hours.size(), 1U);
    std::tm localBinMidpoint{};
    const auto binMidpoint = latest->bin.start + latest->bin.length / 2;
    ASSERT_TRUE(parkere::common::time::toLocalCalendarTime(binMidpoint, localBinMidpoint));
    EXPECT_EQ(profile.hours.front().hour, localBinMidpoint.tm_hour);
    EXPECT_EQ(profile.hours.front().trafficVolume, 100);
}

} // namespace
} // namespace parkere::backend
