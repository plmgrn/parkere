#include <array>
#include <chrono>

#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QUrl>
#include <QVariant>

//#include "backend/adapters/digitraffic_flow_source.hpp"
//#include "backend/adapters/digitraffic_sensor_catalog.hpp"
#include "backend/adapters/helsinki_traffic_source.hpp"
#include "backend/adapters/holiday_day_context_provider.hpp"
#include "backend/adapters/httplib_http_client.hpp"
#include "backend/adapters/system_clock.hpp"
//#include "backend/adapters/tampere_polygon_source.hpp"
#include "backend/adapters/helsinki_polygon_source.hpp"
#include "backend/api/parkere_api.hpp"
#include "backend/app/estimate_projector.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/history/in_memory_estimate_history.hpp"
#include "controller/MapController.h"
#include "math/attribution/directional_kernel_config.hpp"
#include "math/attribution/directional_kernel_mapper.hpp"
#include "model/MapLayersModel.h"
#include "model/ParkingAreaListModel.h"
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

// Search area for traffic sensors (min lon, min lat, max lon, max lat), Helsinki region
//TODO change this box coords
constexpr std::array<double, 4> kTrafficSensorBbox{23.70, 61.45, 23.83, 61.55};

constexpr double kSensorSearchRadiusKm = 10.0;       //max distance of a sensor from a parking area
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
class BackendComposition {
public:
    BackendComposition()
        : polygons_(http_),
          sensors_(http_, kTrafficSensorBbox, kSensorSearchRadiusKm),
          flows_(http_),
          dayContext_(http_),
          mapper_(parkere::math::attribution::DirectionalKernelConfig{}),
          history_(kHistoryCapacity),
          estimationService_({polygons_, sensors_, flows_, dayContext_, clock_},
                             parkere::backend::WeightsProvider{mapper_},
                             parkere::backend::StepInputAssembler{},
                             parkere::backend::EstimateProjector{},
                             history_,
                             parkere::backend::EngineConfig{kBinLength, kMaxCarryForward}),
          api_(history_, estimationService_, parkere::backend::ScoreLevelPolicy{}) {}

    BackendComposition(const BackendComposition&) = delete;
    BackendComposition& operator=(const BackendComposition&) = delete;

    /** @return the API the UI layer talks to */
    parkere::backend::ParkereAPI& api() { return api_; }

private:
    // Infrastructure adapters
    parkere::backend::HttplibHttpClient http_;
    parkere::backend::SystemClock clock_;

    // Data sources
    parkere::backend::HelsinkiPolygonSource polygons_;
    parkere::backend::HelsinkiTrafficSource sensors_;
    parkere::backend::HolidayDayContextProvider dayContext_;

    // Estimation pipeline
    parkere::math::attribution::DirectionalKernelMapper mapper_;
    parkere::backend::InMemoryEstimateHistory history_;
    parkere::backend::OccupancyEstimationService estimationService_;
    parkere::backend::ParkereAPI api_;
};

/** The QML-facing models; grouped so they can be exposed to QML in one place. */
struct UiModels {
    ParkingAreaListModel areas;
    TrafficStationListModel trafficStations;
    MapLayersModel mapLayers;
    SelectionModel selection;
    StatusModel status;
};

/**
 * Exposes the controller and models to QML as initial properties of the root object.
 * Every name here must be declared as a property in Main.qml, otherwise loading fails.
 */
void exposeToQml(QQmlApplicationEngine& engine, MapController& controller, UiModels& models) {
    engine.setInitialProperties({
        {"mapController", QVariant::fromValue(&controller)},
        {"areaModel", QVariant::fromValue(&models.areas)},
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
    BackendComposition backend;
    UiModels models;
    MapController mapController(backend.api(),
                                models.areas,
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
