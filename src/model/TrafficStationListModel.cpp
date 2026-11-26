/**
 * @file TrafficStationListModel.cpp
 * @brief Implements the traffic-station list Model.
 */

#include "model/TrafficStationListModel.h"

#include <QGeoCoordinate>

TrafficStationListModel::TrafficStationListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int TrafficStationListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(stations_.size());
}

QVariant TrafficStationListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};

    const TrafficStation& station =
        stations_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case StationIdRole:
        return QString::fromStdString(station.id);
    case NameRole:
        return QString::fromStdString(station.name);
    case PositionRole:
        return QVariant::fromValue(
            QGeoCoordinate(station.position.lat, station.position.lon));
    case VolumeRole:
        return station.volume;
    default:
        return {};
    }
}

QHash<int, QByteArray> TrafficStationListModel::roleNames() const
{
    return {
        {StationIdRole, "stationId"},
        {NameRole, "name"},
        {PositionRole, "position"},
        {VolumeRole, "volume"},
    };
}

void TrafficStationListModel::setStations(const std::vector<TrafficStation>& stations)
{
    const int oldCount = rowCount();

    beginResetModel();
    stations_ = stations;
    endResetModel();

    if (rowCount() != oldCount)
        emit countChanged();
}
