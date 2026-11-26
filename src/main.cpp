#include <chrono>

#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QUrl>
#include <QVariant>

#include "backend/adapters/helsinki/helsinki_traffic_source.hpp"
#include "backend/adapters/fintraffic_facility_source.hpp"
#include "backend/adapters/holiday_day_context_provider.hpp"
#include "backend/adapters/httplib_http_client.hpp"
#include "backend/adapters/system_clock.hpp"
#include "backend/adapters/helsinki/helsinki_polygon_source.hpp"
#include "backend/adapters/tampere/tampere_polygon_source.hpp"
#include "backend/adapters/tampere/digitraffic_sensor_catalog.hpp"
#include "backend/adapters/tampere/digitraffic_flow_source.hpp"
#include "backend/api/city_parkere_api.hpp"
#include "backend/api/parkere_api.hpp"
#include "backend/app/estimate_projector.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/history/in_memory_estimate_history.hpp"
#include "controller/MapController.h"
#include "math/attribution/directional_kernel_config.hpp"
#include "math/attribution/directional_kernel_mapper.hpp"
#include "math/engine/engine_config.hpp"
#include "model/MapLayersModel.h"
#include "model/ParkingAreaListModel.h"
#include "model/ParkingAreaFilterModel.h"
#include "model/ParkingFacilityListModel.h"
#include "model/SelectionModel.h"
#include "model/StatusModel.h"
#include "model/TrafficStationListModel.h"
#include <QFile>
#include <QTextStream>
#include <QDateTime>

namespace {
    /**
     * Qt message handler that appends every log line to parkere.log
     * in the working directory (GUI-subsystem exes have no console).
     */
    void fileMessageHandler(QtMsgType, const QMessageLogContext&, const QString& message) {
        QFile file("parkere.log");
        if (!file.open(QIODevice::Append | QIODevice::Text)) {
            return; //nothing sensible to do if logging itself fails
        }
        QTextStream(&file) << QDateTime::currentDateTime().toString(Qt::ISODateWithMs)
                        << ' ' << message << '\n';
    }
} // namespace

namespace {

constexpr std::size_t kHistoryCapacity = 576;        //estimates kept in memory (2 days of 5 min bins)
constexpr std::chrono::minutes kBinLength{5};        //time resolution of the estimation engine
constexpr std::chrono::hours kMaxCarryForward{4};    //how long a last-good flow may be reused

/**
 * Composition root for the backend: the only place where concrete adapters are
 * chosen and wired to the ports they implement.
 *
 * Members are declared in dependency order because they hold references to
 * each other, so the object is neither copyable nor movable.
 */
class HelsinkiBackendComposition {
public:
    HelsinkiBackendComposition()
        : polygons_(http_),
          facilities_(http_),
          traffic_(http_),
          dayContext_(http_),
          mapper_(parkere::math::attribution::DirectionalKernelConfig{}),
          history_(kHistoryCapacity),
          estimationService_({polygons_, traffic_, traffic_, dayContext_, clock_},
                             parkere::backend::WeightsProvider{mapper_},
                             parkere::backend::StepInputAssembler{},
                             parkere::backend::EstimateProjector{},
                             history_,
                             parkere::math::engine::EngineConfig{kBinLength, kMaxCarryForward}),
          api_(history_, estimationService_, parkere::backend::ScoreLevelPolicy{}, &facilities_) {}

    HelsinkiBackendComposition(const HelsinkiBackendComposition&) = delete;
    HelsinkiBackendComposition& operator=(const HelsinkiBackendComposition&) = delete;
    HelsinkiBackendComposition(HelsinkiBackendComposition&&) = delete;
    HelsinkiBackendComposition& operator=(HelsinkiBackendComposition&&) = delete;
    ~HelsinkiBackendComposition() = default;

    /** @return the API the UI layer talks to */
    parkere::backend::ParkereAPI& api() { return api_; }

private:
    // Infrastructure adapters
    parkere::backend::HttplibHttpClient http_;
    parkere::backend::SystemClock clock_;

    // Data sources
    parkere::backend::HelsinkiPolygonSource polygons_;
    parkere::backend::FintrafficFacilitySource facilities_;
    parkere::backend::HelsinkiTrafficSource traffic_;
    parkere::backend::HolidayDayContextProvider dayContext_;

    // Estimation pipeline
    parkere::math::attribution::DirectionalKernelMapper mapper_;
    parkere::backend::InMemoryEstimateHistory history_;
    parkere::backend::OccupancyEstimationService estimationService_;
    parkere::backend::ParkereAPI api_;
};

class TampereBackendComposition {
public:
    TampereBackendComposition()
        : polygons_(http_),
          facilities_(http_, parkere::backend::FintrafficFacilitySource::City::Tampere),
          sensors_(http_, {{23.68, 61.47, 23.86, 61.54}}, 30.0),
          flows_(http_),
          dayContext_(http_),
          mapper_(parkere::math::attribution::DirectionalKernelConfig{}),
          history_(kHistoryCapacity),
          estimationService_({polygons_, sensors_, flows_, dayContext_, clock_},
                             parkere::backend::WeightsProvider{mapper_},
                             parkere::backend::StepInputAssembler{},
                             parkere::backend::EstimateProjector{},
                             history_,
                             parkere::math::engine::EngineConfig{kBinLength, kMaxCarryForward}),
          api_(history_, estimationService_, parkere::backend::ScoreLevelPolicy{}, &facilities_) {}

    TampereBackendComposition(const TampereBackendComposition&) = delete;
    TampereBackendComposition& operator=(const TampereBackendComposition&) = delete;
    TampereBackendComposition(TampereBackendComposition&&) = delete;
    TampereBackendComposition& operator=(TampereBackendComposition&&) = delete;
    ~TampereBackendComposition() = default;

    parkere::backend::ParkereAPI& api() { return api_; }

private:
    parkere::backend::HttplibHttpClient http_;
    parkere::backend::SystemClock clock_;

    parkere::backend::TamperePolygonSource polygons_;
    parkere::backend::FintrafficFacilitySource facilities_;
    parkere::backend::DigitrafficSensorCatalog sensors_;
    parkere::backend::DigitrafficFlowSource flows_;
    parkere::backend::HolidayDayContextProvider dayContext_;

    parkere::math::attribution::DirectionalKernelMapper mapper_;
    parkere::backend::InMemoryEstimateHistory history_;
    parkere::backend::OccupancyEstimationService estimationService_;
    parkere::backend::ParkereAPI api_;
};

/** The QML-facing models; grouped so they can be exposed to QML in one place. */
struct UiModels {
    ParkingAreaListModel areas;
    ParkingAreaFilterModel filteredAreas;
    ParkingFacilityListModel facilities;
    TrafficStationListModel trafficStations;
    MapLayersModel mapLayers;
    SelectionModel selection;
    StatusModel status;

    UiModels()
        : filteredAreas(areas) {}
};

/**
 * Exposes the controller and models to QML as initial properties of the root object.
 * Every name here must be declared as a property in Main.qml, otherwise loading fails.
 */
void exposeToQml(QQmlApplicationEngine& engine, MapController& controller, UiModels& models) {
    engine.setInitialProperties({
        {"mapController", QVariant::fromValue(&controller)},
        {"areaModel", QVariant::fromValue(&models.filteredAreas)},
        {"facilityModel", QVariant::fromValue(&models.facilities)},
        {"trafficStationModel", QVariant::fromValue(&models.trafficStations)},
        {"mapLayersModel", QVariant::fromValue(&models.mapLayers)},
        {"selectionModel", QVariant::fromValue(&models.selection)},
        {"statusModel", QVariant::fromValue(&models.status)},
    });
}

} // namespace

int main(int argc, char* argv[]) {
    qInstallMessageHandler(fileMessageHandler); //route all Qt logging to parkere.log
    qInfo() << "parkere starting";               //proves main() was reached at all

    QGuiApplication app(argc, argv);

    // Backend wiring and UI models; both outlive the QML engine
    HelsinkiBackendComposition helsinkiBackend;
    TampereBackendComposition tampereBackend;
    parkere::backend::CityParkereAPI cityBackend(
        parkere::backend::CityParkereAPI::HelsinkiApi{helsinkiBackend.api()},
        parkere::backend::CityParkereAPI::TampereApi{tampereBackend.api()});
    UiModels models;
    MapController mapController(cityBackend,
                                cityBackend,
                                models.areas,
                                models.facilities,
                                models.selection,
                                models.status,
                                models.trafficStations,
                                models.mapLayers);

    QQmlApplicationEngine engine;

    // Log which QML file failed instead of exiting silently with -1
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [](const QUrl& url) {
            qCritical() << "QML object creation failed for" << url;
            QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection);

    exposeToQml(engine, mapController, models);
    engine.loadFromModule("Parkere", "Main");

    // Start data loading from the event loop so the window is shown first; a throwing
    // adapter must not take the whole app down without a message
    QTimer::singleShot(0, &mapController, [&mapController]() {
        try {
            mapController.start();
        } catch (const std::exception& e) {
            qCritical() << "mapController.start() threw:" << e.what(); //shows which adapter failed
        }
    });

    return app.exec();
}
