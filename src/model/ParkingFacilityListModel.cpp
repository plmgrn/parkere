#include "model/ParkingFacilityListModel.h"

#include <QDateTime>
#include <QDebug>
#include <QGeoCoordinate>

ParkingFacilityListModel::ParkingFacilityListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int ParkingFacilityListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(facilities_.size());
}

QVariant ParkingFacilityListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const auto& facility = facilities_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case FacilityIdRole: return QString::fromStdString(facility.id);
    case NameRole: return QString::fromStdString(facility.name);
    case PositionRole:
        return QVariant::fromValue(QGeoCoordinate(facility.position.lat, facility.position.lon));
    case StatusRole: return QString::fromStdString(facility.status);
    case CapacityRole: return facility.capacity.value_or(-1);
    case SpacesAvailableRole: return facility.spacesAvailable.value_or(-1);
    case ReportedCapacityRole: return facility.reportedCapacity.value_or(-1);
    case UtilizationTimeRole:
        return QDateTime::fromString(QString::fromStdString(facility.utilizationTime), Qt::ISODateWithMs);
    case UsageRole: return QString::fromStdString(facility.usage);
    case OpenNowRole:
        return facility.openNow ? QVariant(*facility.openNow) : QVariant();
    default: return {};
    }
}

QHash<int, QByteArray> ParkingFacilityListModel::roleNames() const
{
    return {{FacilityIdRole, "facilityId"}, {NameRole, "name"}, {PositionRole, "position"},
            {StatusRole, "facilityStatus"}, {CapacityRole, "capacity"},
            {SpacesAvailableRole, "spacesAvailable"}, {ReportedCapacityRole, "reportedCapacity"},
            {UtilizationTimeRole, "utilizationTime"}, {UsageRole, "usage"}, {OpenNowRole, "openNow"}};
}

void ParkingFacilityListModel::setFacilities(const std::vector<ParkingFacility>& facilities)
{
    beginResetModel();
    facilities_ = facilities;
    for (auto& facility : facilities_) {
        if (facility.spacesAvailable
            && !QDateTime::fromString(QString::fromStdString(facility.utilizationTime), Qt::ISODateWithMs).isValid()) {
            qWarning() << "Invalid Fintraffic utilization timestamp for"
                       << QString::fromStdString(facility.id);
            facility.spacesAvailable.reset();
            facility.reportedCapacity.reset();
            facility.openNow.reset();
        }
    }
    endResetModel();
}

QVariantMap ParkingFacilityListModel::facilityData(const QString& id) const
{
    for (int row = 0; row < rowCount(); ++row) {
        if (data(index(row), FacilityIdRole).toString() != id)
            continue;
        QVariantMap result;
        const auto roles = roleNames();
        for (auto it = roles.cbegin(); it != roles.cend(); ++it)
            result.insert(QString::fromUtf8(it.value()), data(index(row), it.key()));
        result.insert(QStringLiteral("isFacility"), true);
        return result;
    }
    return {};
}
