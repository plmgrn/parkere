#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QVariant>
#include <array>
#include <chrono>
#include <iomanip>
#include <memory>
#include <string>
#include <vector>
#include <utility>
#include <iostream>
#include <api/json.hpp> // https://github.com/nlohmann/json
#include "api/api_utility.hpp" 

using nlohmann::json;

const APIUtility::HTTPClientParams DIGITRAFFIC_PARAMS(
    "https://tie.digitraffic.fi",
    {{"Digitraffic-User", "parkere"}, {"Accept-Encoding", "gzip"}}
);

#include "controller/MapController.h"
#include "backend/adapters/digitraffic_flow_source.hpp"
#include "backend/adapters/digitraffic_sensor_catalog.hpp"
#include "backend/adapters/holiday_day_context_provider.hpp"
#include "backend/adapters/tampere_polygon_source.hpp"
#include "backend/api/parkere_api.hpp"
#include "backend/app/estimate_projector.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/history/in_memory_estimate_history.hpp"
#include "backend/ports/i_clock.hpp"
#include "backend/ports/i_http_client.hpp"
#include "model/ParkingAreaListModel.h"
#include "model/TrafficStationListModel.h"
#include "model/MapLayersModel.h"
#include "model/MockParkereAPI.h"
#include "model/SelectionModel.h"
#include "model/StatusModel.h"
#include "math/attribution/directional_kernel_config.hpp"
#include "math/attribution/directional_kernel_mapper.hpp"
#include "httplib.h"

namespace {

class HttplibHttpClient final : public parkere::backend::IHttpClient {
public:
    parkere::backend::Result<std::string> get(
        const std::string& url,
        const parkere::backend::HeaderMap& headers = {}) override {
        const std::size_t schemeEnd = url.find("://");
        if (schemeEnd == std::string::npos || url.compare(0, schemeEnd, "https") != 0) {
            return parkere::backend::Error{
                parkere::backend::Error::Code::InvalidArgument,
                "Unsupported or malformed HTTPS URL"};
        }

        const std::size_t authorityStart = schemeEnd + 3;
        const std::size_t pathStart = url.find('/', authorityStart);
        const std::string authority = url.substr(
            authorityStart, pathStart == std::string::npos ? std::string::npos
                                                            : pathStart - authorityStart);
        if (authority.empty()) {
            return parkere::backend::Error{
                parkere::backend::Error::Code::InvalidArgument,
                "HTTPS URL has no host"};
        }
        const std::string path = pathStart == std::string::npos ? "/" : url.substr(pathStart);

        httplib::Client client("https://" + authority);
        client.set_connection_timeout(5);
        client.set_read_timeout(15);
        httplib::Headers requestHeaders;
        for (const auto& [name, value] : headers)
            requestHeaders.emplace(name, value);

        const httplib::Result response = client.Get(path, requestHeaders);
        if (!response) {
            return parkere::backend::Error{
                parkere::backend::Error::Code::MissingData,
                "HTTPS GET failed for " + url + ": " + httplib::to_string(response.error())};
        }
        if (response->status < 200 || response->status >= 300) {
            return parkere::backend::Error{
                parkere::backend::Error::Code::MissingData,
                "HTTPS GET returned status " + std::to_string(response->status) + " for " + url};
        }
        return response->body;
    }
};

class SystemClock final : public parkere::backend::IClock {
public:
    parkere::backend::TimePoint now() const override {
        return std::chrono::time_point_cast<std::chrono::seconds>(
            std::chrono::system_clock::now());
    }
};

} // namespace

#ifdef PARKERE_HAS_MATH

#include "parkere_math.hpp"



namespace {

using namespace std::chrono;
using namespace parkere::math;

int reportError(const std::string& operation, const common::Error& error) {
    std::cerr << operation << " failed: " << error.message << '\n';
    return 1;
}

void printEstimates(const engine::StepResult& result) {
    for (const auto& estimate : result.estimates) {
        std::cout << "  " << estimate.polygonId
                  << ": arrivals=" << estimate.arrivals.mean
                  << ", departures=" << estimate.departures.mean
                  << ", parked-demand=" << estimate.parkedDemand.mean
                  << ", free-spaces=" << estimate.freeSpaces.mean
                  << ", imputed-share=" << estimate.provenance.imputedShare
                  << '\n';
    }
}

}  // namespace

#ifdef NOT_USED
int main() {
  
    //API demo code
    auto cli = APIUtility::create_http_client(DIGITRAFFIC_PARAMS);
    auto res = cli.Get("/api/info/v1/update-times");
    if (APIUtility::is_valid_response(res)) {
        std::cout << "request success" << std::endl;
        std::cout << json::parse(res->body)["dataUpdatedTime"] << std::endl;
    } else {
        std::cout << "request failed" << std::endl;
    }
  
  
    // math engine demo code
    using namespace parkere;
    using namespace std::chrono;
    using std::vector;

    constexpr seconds binLength = minutes{5};
    const vector<parking::ParkingPolygon> polygons{
        {"west-lot", {23.7500, 61.5000}, 120.0, {}},
        {"east-lot", {23.7600, 61.5000}, 80.0, {}}};
    const vector<math::traffic::DirectedSensor> sensors{
        {"demo-detector", 1, {23.7550, 61.5000}, math::common::Degrees{90.0}},
        {"demo-detector", 2, {23.7550, 61.5000}, math::common::Degrees{270.0}}};

    // The TBI adapter supplies these from its map/configuration data once at startup.
    const math::attribution::DirectionalKernelMapper mapper{
        math::attribution::DirectionalKernelConfig{}};
    const auto weights = mapper.build(sensors, polygons);
    if (!weights.ok()) {
        return reportError("Building sensor-to-polygon weights", *weights.error());
    }

    // Placeholder profile values: replace with the caller's calibrated resident baseline.
    const math::baseline::BaselineTable baselineTable{{
        {"west-lot", math::timebase::DayType::Weekday, 8, {0.0, 0.0}},
        {"east-lot", math::timebase::DayType::Weekday, 8, {0.0, 0.0}}}};
    const auto baseline = math::baseline::ProfileBaselineModel::create(
        baselineTable, hours{1}, binLength, math::baseline::Interpolation::Step);
    if (!baseline.ok()) {
        return reportError("Creating the baseline model", *baseline.error());
    }

    auto engineResult = math::engine::EstimationEngine::create(
        std::make_shared<math::traffic::RateToCountNormalizer>(),
        *baseline.value(),
        std::make_shared<math::estimation::AccumulatingEstimator>(),
        *weights.value(),
        polygons,
        math::engine::EngineConfig{binLength, hours{4}},
        std::make_shared<math::engine::InMemoryLastGoodFlowStore>());
    if (!engineResult.ok()) {
        return reportError("Creating the estimation engine", *engineResult.error());
    }
    const auto& engine = *engineResult.value();

    // The caller owns and feeds back state between bins; the engine retains last-good flows.
    auto state = math::engine::EngineState::zeroFor(polygons);
    // Keep this clock basis aligned with the baseline profile and daily-reset setting.
    const sys_seconds firstBin{sys_days{year{2024} / January / 8} + hours{8}};

    for (int step = 0; step < 2; ++step) {
        const math::timebase::TimeBin bin{firstBin + minutes{5 * step}, binLength};
        const auto quality = step == 0
            ? math::traffic::DataQuality::Ok
            : math::traffic::DataQuality::Faulty;
        // Each record contains the sensor key, exact fixed window, rate in veh/h, and data quality.
        const vector<math::traffic::RawFlowObservation> flows{
            {"demo-detector", 1, bin, math::common::RateVehPerHour{60.0}, quality},
            {"demo-detector", 2, bin, math::common::RateVehPerHour{36.0 + 12.0 * step},
             math::traffic::DataQuality::Ok}};

        const auto result = engine.step(
            {bin, math::timebase::DayType::Weekday, flows}, state);
        if (!result.ok()) {
            return reportError("Estimating a time bin", *result.error());
        }

        const year_month_day date{floor<days>(bin.start)};
        const hh_mm_ss time{bin.start - floor<days>(bin.start)};
        std::cout << "Bin starting " << static_cast<int>(date.year()) << '-'
                  << std::setfill('0') << std::setw(2) << static_cast<unsigned>(date.month())
                  << '-' << std::setw(2) << static_cast<unsigned>(date.day()) << ' '
                  << std::setw(2) << time.hours().count() << ':'
                  << std::setw(2) << time.minutes().count() << std::setfill(' ')
                  << (step == 1 ? " (direction 1 carried from last good input)" : "")
                  << ":\n";
        printEstimates(*result.value());
        state = result.value()->state;
    }

    return 0;
}
#endif
#endif



int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // The only place where the IParkereAPI implementation is chosen.
#ifdef PARKERE_USE_MOCK_API
    MockParkereAPI api;
#else
    constexpr std::array<double, 4> tampereCenterBbox{23.70, 61.45, 23.83, 61.55};
    HttplibHttpClient http;
    parkere::backend::TamperePolygonSource polygons(http, tampereCenterBbox);
    parkere::backend::DigitrafficSensorCatalog sensors(http, tampereCenterBbox, 10.0);
    parkere::backend::DigitrafficFlowSource flows(http);
    parkere::backend::HolidayDayContextProvider dayContext(http);
    SystemClock clock;
    parkere::math::attribution::DirectionalKernelMapper mapper(
        parkere::math::attribution::DirectionalKernelConfig{});
    parkere::backend::WeightsProvider weights(mapper);
    parkere::backend::InMemoryEstimateHistory history(576);
    parkere::backend::OccupancyEstimationService estimationService(
        {polygons, sensors, flows, dayContext, clock},
        std::move(weights),
        parkere::backend::StepInputAssembler{},
        parkere::backend::EstimateProjector{},
        history,
        parkere::backend::EngineConfig{std::chrono::minutes{5}, std::chrono::hours{4}});
    parkere::backend::ParkereAPI api(
        history, estimationService, parkere::backend::ScoreLevelPolicy{});
#endif

    ParkingAreaListModel areaModel;
    TrafficStationListModel trafficStationModel;
    MapLayersModel mapLayersModel;
    SelectionModel selectionModel;
    StatusModel statusModel;
    MapController mapController(api,
                                areaModel,
                                selectionModel,
                                statusModel,
                                trafficStationModel,
                                mapLayersModel);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.setInitialProperties({
        {"mapController", QVariant::fromValue(&mapController)},
        {"areaModel", QVariant::fromValue(&areaModel)},
        {"trafficStationModel", QVariant::fromValue(&trafficStationModel)},
        {"mapLayersModel", QVariant::fromValue(&mapLayersModel)},
        {"selectionModel", QVariant::fromValue(&selectionModel)},
        {"statusModel", QVariant::fromValue(&statusModel)},
    });
    engine.loadFromModule("Parkere", "Main");

    mapController.start();

    return app.exec();
}
