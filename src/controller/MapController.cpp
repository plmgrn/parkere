#include "controller/MapController.h"

#include "common/time_utils.hpp"
#include "model/ParkingAreaListModel.h"
#include "model/ParkingFacilityListModel.h"
#include "model/SelectionModel.h"
#include "model/StatusModel.h"
#include "model/TrafficStationListModel.h"
#include "model/MapLayersModel.h"

#include <QDebug>
#include <QMetaObject>
#include <QPointer>
#include <QTime>

#include <chrono>
#include <string>
#include <vector>

MapController::MapController(IParkereAPI& api,
                             ICitySelector& citySelector,
                             ::parkere::common::ILogger& logger,
                             ParkingAreaListModel& areas,
                             ParkingFacilityListModel& facilities,
                             SelectionModel& selection,
                             StatusModel& status,
                             TrafficStationListModel& trafficStations,
                             MapLayersModel& mapLayers,
                             QObject* parent)
    : QObject(parent)
    , api_(api)
    , citySelector_(citySelector)
    , logger_(logger)
    , areas_(areas)
    , facilities_(facilities)
    , selection_(selection)
    , status_(status)
    , trafficStations_(trafficStations)
    , mapLayers_(mapLayers)
{
    // The backend may notify from another thread, so the result is always
    // handled on the thread of the Controller (the UI thread).
    const QPointer<MapController> guard(this);
    api_.addUpdateListener([guard](const DataStatus& result) {
        if (!guard)
            return;
        QMetaObject::invokeMethod(guard.data(), [guard, result]() {
            if (guard)
                guard->onUpdateFinished(result);
        }, Qt::QueuedConnection);
    });
}

void MapController::start()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime selectedTime(now.date(), QTime(now.time().hour(), 0));
    selection_.setSelectedTime(selectedTime);
    areas_.setSelectedTime(selectedTime);
    refresh();
}

void MapController::selectArea(const QString& areaId)
{
    selection_.selectArea(areaId, areas_);
}

void MapController::clearSelection()
{
    selection_.clearSelection();
}

void MapController::selectFacility(const QString& facilityId)
{
    selection_.selectFacility(facilityId, facilities_);
}

void MapController::setSelectedTime(const QDateTime& time)
{
    if (!time.isValid())
        return;
    selection_.setSelectedTime(time);
    areas_.setSelectedTime(time);
    updateEstimates();
    updateTrafficStations();
    updateSelection();
}

void MapController::setTrafficLayerVisible(bool visible)
{
    mapLayers_.setTrafficVisible(visible);
}

void MapController::setSourceMode(const QString& mode)
{
    if (mode != "all" && mode != "areas" && mode != "facilities")
        return;
    if (mode == sourceMode_)
        return;
    sourceMode_ = mode;
    clearSelection();
    emit sourceModeChanged();
}

QString MapController::currentCity() const
{
    return currentCity_ == City::Tampere ? QStringLiteral("Tampere")
                                         : QStringLiteral("Helsinki");
}

void MapController::setCity(const QString& city)
{
    const QString normalized = city.trimmed();
    City selectedCity;
    if (normalized == QStringLiteral("Helsinki"))
        selectedCity = City::Helsinki;
    else if (normalized == QStringLiteral("Tampere"))
        selectedCity = City::Tampere;
    else {
        QString message;
        QDebug output(&message);
        output << "Ignoring unsupported city:" << city;
        logger_.log(::parkere::common::LogLevel::Warning,
                    message.toStdString());
        return;
    }
    if (selectedCity == currentCity_)
        return;

    citySelector_.setCity(selectedCity);
    currentCity_ = selectedCity;
    emit currentCityChanged();

    clearSelection();
    trafficStations_.setStations({});
    areas_.setAreas({});
    facilities_.setFacilities({});
    if (status_.loading()) {
        // The newly selected city has its own backend update; the previous city's
        // loading state must not suppress that request.
        api_.requestUpdate();
    } else {
        refresh();
    }
}

void MapController::refresh()
{
    if (status_.loading())
        return;
    status_.setLoading();
    api_.requestUpdate();
}

void MapController::onUpdateFinished(const DataStatus& result)
{
    status_.setResult(result.ok, QString::fromStdString(result.message));
    const auto facilities = api_.parkingFacilities();
    facilities_.setFacilities(facilities);
    logger_.log(::parkere::common::LogLevel::Info,
                "Parking facilities available: " + std::to_string(facilities.size()));
    if (!result.ok && !result.parkingDataUpdated) {
        if (areas_.rowCount() == 0)
            areas_.setAreas(api_.parkingAreas());
        updateSelection();
        return;   // Keep showing the previous data
    }

    areas_.setAreas(api_.parkingAreas());
    updateEstimates();
    updateTrafficStations();
    updateSelection();
}

void MapController::updateEstimates()
{
    const QDateTime selectedTime = selection_.selectedTime();
    if (!selectedTime.isValid())
        return;

    if (!estimateAvailable(selectedTime)) {
        areas_.setEstimates({});
        return;
    }

    const TimePoint time = toTimePoint(selectedTime);
    std::vector<OccupancyEstimate> estimates;
    for (const ParkingAreaId& areaId : areas_.areaIds()) {
        if (const auto estimate = api_.estimateFor(areaId, time))
            estimates.push_back(*estimate);
    }
    areas_.setEstimates(estimates);
}

void MapController::updateTrafficStations()
{
    const QDateTime selectedTime = selection_.selectedTime();
    if (!selectedTime.isValid()) {
        trafficStations_.setStations({});
        return;
    }

    const TimePoint time = toTimePoint(selectedTime);
    trafficStations_.setStations(api_.trafficStations(time));
}

void MapController::updateSelection()
{
    if (!selection_.hasSelection())
        return;
    if (selection_.isFacility()) {
        selectFacility(selection_.selectedAreaId());
        return;
    }
    selectArea(selection_.selectedAreaId());
}

TimePoint MapController::toTimePoint(const QDateTime& time)
{
    return ::parkere::common::time::fromUnixMilliseconds(
        std::chrono::milliseconds{time.toMSecsSinceEpoch()});
}

bool MapController::estimateAvailable(const QDateTime& time) const
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime earliest = now.addDays(-365);
    const QDateTime latest = now.addDays(30);
    return time >= earliest && time <= latest;
}
