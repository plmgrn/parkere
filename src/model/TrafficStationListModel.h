#pragma once

#include "model/ParkingTypes.h"

#include <QAbstractListModel>
#include <vector>

class TrafficStationListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role {
        StationIdRole = Qt::UserRole + 1,
        NameRole,
        PositionRole,
        VolumeRole
    };

    explicit TrafficStationListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setStations(const std::vector<TrafficStation>& stations);

signals:
    void countChanged();

private:
    std::vector<TrafficStation> stations_;
};
