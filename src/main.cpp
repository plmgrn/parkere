#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QVariant>

#include "controller/MapController.h"
#include "model/MockParkereAPI.h"
#include "model/ParkingAreaListModel.h"
#include "model/SelectionModel.h"
#include "model/StatusModel.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // The only place where the IParkereAPI implementation is chosen.
    // MockParkereAPI is replaced with the real ParkereAPI once the backend is ready.
    // Declared first, so that it is destroyed after the Controller.
    MockParkereAPI api;

    ParkingAreaListModel areaModel;
    SelectionModel selectionModel;
    StatusModel statusModel;
    MapController mapController(api, areaModel, selectionModel, statusModel);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.setInitialProperties({
        {"mapController", QVariant::fromValue(&mapController)},
        {"areaModel", QVariant::fromValue(&areaModel)},
        {"selectionModel", QVariant::fromValue(&selectionModel)},
        {"statusModel", QVariant::fromValue(&statusModel)},
    });
    engine.loadFromModule("Parkere", "Main");

    mapController.start();

    return app.exec();
}
