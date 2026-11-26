#pragma once

/**
 * @file TrafficStationListModel.h
 * @brief Declares the Qt list Model for traffic stations.
 */

#include "contract/ParkingTypes.h"

#include <QAbstractListModel>
#include <vector>

/**
 * @brief Exposes traffic-station data as a Qt list Model.
 */
class TrafficStationListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    /**
     * @brief Roles exposed to QML for each traffic station.
     */
    enum Role {
        StationIdRole = Qt::UserRole + 1,
        NameRole,
        PositionRole,
        VolumeRole
    };

    /**
     * @brief Creates an empty traffic-station Model.
     * @param parent The QObject parent.
     */
    explicit TrafficStationListModel(QObject* parent = nullptr);

    /**
     * @brief Gets the number of stations.
     * @param parent The parent index.
     * @return The top-level row count, or zero for a child index.
     */
    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;

    /**
     * @brief Gets a role value for a station row.
     * @param index The row index.
     * @param role The requested role.
     * @return The role value, or an invalid QVariant for an invalid index.
     */
    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

    /**
     * @brief Gets the QML names for the Model roles.
     * @return The role-name map.
     */
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief Replaces the traffic-station data.
     * @param stations The new stations.
     */
    void setStations(const std::vector<TrafficStation>& stations);

signals:
    /** @brief Emitted when the source row count changes. */
    void countChanged();

private:
    std::vector<TrafficStation> stations_;
};
