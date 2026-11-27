#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QMutex>
#include <QMutexLocker>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QUrl>
#include <QVariant>

#include "common/logger.hpp"
#include "common/parkere_config.hpp"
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
#include <string>

namespace {

/**
 * @brief Routes injected application messages through Qt's message system.
 * @note The file sink is installed by main before application logging begins.
 * @policy Stack-owned in main; its lifetime covers every injected logger reference.
 */
class QtLogger final : public ::parkere::common::ILogger {
public:
    /**
     * @brief Sends a message to the configured Qt message handler.
     * @param level The application message severity.
     * @param message The message text.
     * @return Nothing.
     */
    void log(::parkere::common::LogLevel level, std::string_view message) override
    {
        const QString text = QString::fromStdString(std::string(message));
        switch (level) {
        case ::parkere::common::LogLevel::Info:
            qInfo().noquote() << text;
            break;
        case ::parkere::common::LogLevel::Warning:
            qWarning().noquote() << text;
            break;
        case ::parkere::common::LogLevel::Error:
            qCritical().noquote() << text;
            break;
        }
    }
};

    /**
     * @brief Appends Qt messages to parkere.log in the working directory.
     * @param type Qt message severity, unused by this sink.
     * @param context Qt message context, unused by this sink.
     * @param message Message text to append.
     * @return Nothing.
     * @owner This is the process-wide sink for Qt messages.
     * @policy Injected application messages are forwarded through Qt; QML and
     * framework messages reach this handler directly.
     */
    void fileMessageHandler(QtMsgType type,
                            const QMessageLogContext& context,
                            const QString& message) {
        Q_UNUSED(type);
        Q_UNUSED(context);

        // Qt can invoke the handler from the UI and backend threads.
        static QMutex messageMutex;
        const QMutexLocker lock(&messageMutex);
        QFile file("parkere.log");
        if (!file.open(QIODevice::Append | QIODevice::Text)) {
            return; //nothing sensible to do if logging itself fails
        }
        QTextStream(&file) << QDateTime::currentDateTime().toString(Qt::ISODateWithMs)
                        << ' ' << message << '\n';
    }
} // namespace

namespace {
namespace config = parkere::common::config;

/**
 * @brief Composes the Helsinki backend from concrete adapters and services.
 * Composition root for the backend: the only place where concrete adapters are
 * chosen and wired to the ports they implement.
 *
 * Members are declared in dependency order because they hold references to
 * each other, so the object is neither copyable nor movable.
 * @policy Owns collaborators by value in declaration order; services borrow adapters that outlive them.
 */
class HelsinkiBackendComposition {
public:
    /**
     * @brief Creates the Helsinki backend composition.
     * @param logger Injected thread-safe application logger.
     */
    explicit HelsinkiBackendComposition(::parkere::common::ILogger& logger)
        : polygons_(http_, logger),
          facilities_(http_),
          traffic_(http_),
          dayContext_(http_),
          mapper_(parkere::math::attribution::DirectionalKernelConfig{}),
          history_(config::kHistoryCapacityBins),
          estimationService_({polygons_, traffic_, traffic_, dayContext_, clock_},
                             parkere::backend::WeightsProvider{mapper_},
                             parkere::backend::StepInputAssembler{},
                             parkere::backend::EstimateProjector{},
                             history_,
                             parkere::math::engine::EngineConfig{
                                 config::kEstimationBinLength, config::kMaxCarryForward}),
          api_(history_, estimationService_, parkere::backend::ScoreLevelPolicy{},
               logger, &facilities_) {}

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

/**
 * @brief Composes the Tampere backend from concrete adapters and services.
 * @policy Owns collaborators by value in declaration order; services borrow adapters that outlive them.
 */
class TampereBackendComposition {
public:
    /**
     * @brief Creates the Tampere backend composition.
     * @param logger Injected thread-safe application logger.
     */
    explicit TampereBackendComposition(::parkere::common::ILogger& logger)
        : polygons_(http_),
          facilities_(http_, parkere::backend::FintrafficFacilitySource::City::Tampere),
          sensors_(http_, {{23.68, 61.47, 23.86, 61.54}}, 30.0),
          flows_(http_),
          dayContext_(http_),
          mapper_(parkere::math::attribution::DirectionalKernelConfig{}),
          history_(config::kHistoryCapacityBins),
          estimationService_({polygons_, sensors_, flows_, dayContext_, clock_},
                             parkere::backend::WeightsProvider{mapper_},
                             parkere::backend::StepInputAssembler{},
                             parkere::backend::EstimateProjector{},
                             history_,
                             parkere::math::engine::EngineConfig{
                                 config::kEstimationBinLength, config::kMaxCarryForward}),
          api_(history_, estimationService_, parkere::backend::ScoreLevelPolicy{},
               logger, &facilities_) {}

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

/**
 * @brief Groups the QML-facing Models for exposure to the View.
 * @note The injected logger must outlive these Models.
 * @policy Owns each Model by value. `areas` is declared before the proxy so it
 * outlives it. The QML engine receives non-owning pointers.
 */
struct UiModels {
    ParkingAreaListModel areas;
    ParkingAreaFilterModel filteredAreas;
    ParkingFacilityListModel facilities;
    TrafficStationListModel trafficStations;
    MapLayersModel mapLayers;
    SelectionModel selection;
    StatusModel status;

    /**
     * @brief Creates the UI Models and injects their required logger.
     * @param logger Thread-safe application logger.
     */
    explicit UiModels(::parkere::common::ILogger& logger)
        : filteredAreas(areas), facilities(logger) {}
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
    /** @policy Installs the process-wide Qt message handler defined above. */
    qInstallMessageHandler(fileMessageHandler); //route all Qt logging to parkere.log
    QtLogger logger;
    logger.log(::parkere::common::LogLevel::Info, "parkere starting");

    QGuiApplication app(argc, argv);

    // Backend wiring and UI models; both outlive the QML engine
    HelsinkiBackendComposition helsinkiBackend(logger);
    TampereBackendComposition tampereBackend(logger);
    parkere::backend::CityParkereAPI cityBackend(
        parkere::backend::CityParkereAPI::HelsinkiApi{helsinkiBackend.api()},
        parkere::backend::CityParkereAPI::TampereApi{tampereBackend.api()},
        logger);
    UiModels models(logger);
    MapController mapController(cityBackend,
                                cityBackend,
                                logger,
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
        [&logger](const QUrl& url) {
            QString message;
            QDebug output(&message);
            output << "QML object creation failed for" << url;
            logger.log(
                ::parkere::common::LogLevel::Error,
                message.toStdString());
            QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection);

    exposeToQml(engine, mapController, models);
    engine.loadFromModule("Parkere", "Main");

    // Start data loading from the event loop so the window is shown first; a throwing
    // adapter must not take the whole app down without a message
    QTimer::singleShot(0, &mapController, [&mapController, &logger]() {
        try {
            mapController.start();
        } catch (const std::exception& e) {
            logger.log(
                ::parkere::common::LogLevel::Error,
                std::string{"mapController.start() threw: "} + e.what());
        }
    });

    return app.exec();
}
