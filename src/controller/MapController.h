#pragma once

// Handles the user's actions and updates the Models.
// Only part of the UI that calls the backend; depends only on IParkereAPI,
// never on a concrete backend class.

#include "model/IParkereAPI.h"

#include <QDateTime>
#include <QObject>
#include <QString>

class ParkingAreaListModel;
class SelectionModel;
class StatusModel;
class TrafficStationListModel;
class MapLayersModel;

class MapController : public QObject {
    Q_OBJECT

public:
    MapController(IParkereAPI& api,
                  ParkingAreaListModel& areas,
                  SelectionModel& selection,
                  StatusModel& status,
                  TrafficStationListModel& trafficStations,
                  MapLayersModel& mapLayers,
                  QObject* parent = nullptr);

    // Sets the selected time to the current hour and fetches the data.
    void start();

    Q_INVOKABLE void selectArea(const QString& areaId);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void setSelectedTime(const QDateTime& time);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setTrafficLayerVisible(bool visible);

private:
    void onUpdateFinished(const DataStatus& status);
    void updateEstimates();
    void updateSelection();
    void updateTrafficStations();

    static TimePoint toTimePoint(const QDateTime& time);
    bool estimateAvailable(const QDateTime& time) const;

    IParkereAPI& api_;
    ParkingAreaListModel& areas_;
    SelectionModel& selection_;
    StatusModel& status_;
    TrafficStationListModel& trafficStations_;
    MapLayersModel& mapLayers_;
};
