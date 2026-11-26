#pragma once

// Handles the user's actions and updates the Models.
// Only part of the UI that calls the backend; depends only on IParkereAPI,
// never on a concrete backend class.

#include "contract/IParkereAPI.h"
#include "contract/ICitySelector.h"

#include <QDateTime>
#include <QObject>
#include <QString>

class ParkingAreaListModel;
class ParkingFacilityListModel;
class SelectionModel;
class StatusModel;
class TrafficStationListModel;
class MapLayersModel;

class MapController : public QObject {
    Q_OBJECT

public:
    MapController(IParkereAPI& api,
                  ICitySelector& citySelector,
                  ParkingAreaListModel& areas,
                  ParkingFacilityListModel& facilities,
                  SelectionModel& selection,
                  StatusModel& status,
                  TrafficStationListModel& trafficStations,
                  MapLayersModel& mapLayers,
                  QObject* parent = nullptr);

    // Sets the selected time to the current hour and fetches the data.
    void start();

    Q_INVOKABLE void selectArea(const QString& areaId);
    Q_INVOKABLE void selectFacility(const QString& facilityId);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void setSelectedTime(const QDateTime& time);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setTrafficLayerVisible(bool visible);
    Q_INVOKABLE void setSourceMode(const QString& mode);
    Q_INVOKABLE void setCity(const QString& city);

    Q_PROPERTY(QString currentCity READ currentCity NOTIFY currentCityChanged)
    [[nodiscard]] QString currentCity() const { return currentCity_; }
    Q_SIGNAL void currentCityChanged();

    Q_PROPERTY(QString sourceMode READ sourceMode NOTIFY sourceModeChanged)
    [[nodiscard]] QString sourceMode() const { return sourceMode_; }
    Q_SIGNAL void sourceModeChanged();

private:
    void onUpdateFinished(const DataStatus& result);
    void updateEstimates();
    void updateSelection();
    void updateTrafficStations();

    static TimePoint toTimePoint(const QDateTime& time);
    [[nodiscard]] bool estimateAvailable(const QDateTime& time) const;

    IParkereAPI& api_;
    ICitySelector& citySelector_;
    ParkingAreaListModel& areas_;
    ParkingFacilityListModel& facilities_;
    SelectionModel& selection_;
    StatusModel& status_;
    TrafficStationListModel& trafficStations_;
    MapLayersModel& mapLayers_;
    QString currentCity_{"Helsinki"};
    QString sourceMode_{"all"};
};
