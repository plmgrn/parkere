#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include "model/MockParkereAPI.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // The only place where the IParkereAPI implementation is chosen.
    // MockParkereAPI is replaced with the real ParkereAPI once the backend is ready.
    MockParkereAPI api;

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Parkere", "Main");

    return app.exec();
}
