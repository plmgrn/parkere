#pragma once

#include "contract/IParkereAPI.h"
#include "contract/ICitySelector.h"
#include "common/logger.hpp"

#include <QDateTime>
#include <QObject>
#include <QString>

class ParkingAreaListModel;
class ParkingFacilityListModel;
class SelectionModel;
class StatusModel;
class TrafficStationListModel;
class MapLayersModel;

/**
 * @brief Handles user actions and updates the UI Models through the API contract.
 * @policy Borrows the API, Models, and logger; they must outlive this Controller.
 * A QObject parent owns the Controller when provided; otherwise its creator owns it.
 * Queued callbacks use QPointer to guard, not own, the Controller.
 */
class MapController : public QObject {
    Q_OBJECT

public:
    /**
     * @brief Creates the Controller and registers for API updates.
     * @param api API contract used for parking data.
     * @param citySelector Selected-city control implemented by the API facade.
     * @param logger Thread-safe application logger.
     * @param areas Source Model for parking areas.
     * @param facilities Model for parking facilities.
     * @param selection Model for the current selection.
     * @param status Model for loading and update status.
     * @param trafficStations Model for traffic stations.
     * @param mapLayers Model for map-layer visibility.
     * @param parent QObject parent.
     */
    MapController(IParkereAPI& api,
                  ICitySelector& citySelector,
                  ::parkere::common::ILogger& logger,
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

    /**
     * @brief Selects the city and refreshes its data.
     * @param city City name supplied by the View.
     */
    Q_INVOKABLE void setCity(const QString& city);

    Q_PROPERTY(QString currentCity READ currentCity NOTIFY currentCityChanged)
    [[nodiscard]] QString currentCity() const;
    Q_SIGNAL void currentCityChanged();

    Q_PROPERTY(QString sourceMode READ sourceMode NOTIFY sourceModeChanged)
    [[nodiscard]] QString sourceMode() const { return sourceMode_; }
    Q_SIGNAL void sourceModeChanged();

private:
    /**
     * @brief Applies update results to the UI Models and current selection.
     * @param result Result returned by the selected backend API.
     */
    void onUpdateFinished(const DataStatus& result);
    void updateEstimates();
    void updateSelection();
    void updateTrafficStations();

    /**
     * @brief Converts a Qt timestamp using the shared system-time helper.
     * @param time The valid Qt timestamp.
     * @return The timestamp converted to the contract system-time representation.
     * @note Epoch conversion is owned by `parkere::common::time::fromUnixMilliseconds`.
     * @unverified Precision differences between Qt milliseconds and TimePoint remain unverified.
     */
    static TimePoint toTimePoint(const QDateTime& time);
    [[nodiscard]] bool estimateAvailable(const QDateTime& time) const;

    IParkereAPI& api_;
    ICitySelector& citySelector_;
    /** @brief Injected application logger, which outlives this Controller. */
    ::parkere::common::ILogger& logger_;
    ParkingAreaListModel& areas_;
    ParkingFacilityListModel& facilities_;
    SelectionModel& selection_;
    StatusModel& status_;
    TrafficStationListModel& trafficStations_;
    MapLayersModel& mapLayers_;
    City currentCity_{City::Helsinki};
    QString sourceMode_{"all"};
};
