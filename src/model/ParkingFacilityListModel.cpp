/**
 * @file ParkingFacilityListModel.cpp
 * @brief Implements the parking-facility list Model.
 */

#include "model/ParkingFacilityListModel.h"

#include <QDateTime>
#include <QDebug>
#include <QGeoCoordinate>

namespace {

QVariant facilityRoleValue(const ParkingFacility& facility, int role)
{
    switch (role) {
    case ParkingFacilityListModel::FacilityIdRole:
        return QString::fromStdString(facility.id);
    case ParkingFacilityListModel::NameRole:
        return QString::fromStdString(facility.name);
    case ParkingFacilityListModel::PositionRole:
        return QVariant::fromValue(QGeoCoordinate(facility.position.lat, facility.position.lon));
    case ParkingFacilityListModel::StatusRole:
        return QString::fromStdString(facility.status);
    case ParkingFacilityListModel::CapacityRole:
        return facility.capacity.value_or(-1);
    case ParkingFacilityListModel::SpacesAvailableRole:
        return facility.spacesAvailable.value_or(-1);
    case ParkingFacilityListModel::ReportedCapacityRole:
        return facility.reportedCapacity.value_or(-1);
    case ParkingFacilityListModel::UtilizationTimeRole:
        return QDateTime::fromString(QString::fromStdString(facility.utilizationTime),
                                     Qt::ISODateWithMs);
    case ParkingFacilityListModel::UsageRole:
        return QString::fromStdString(facility.usage);
    case ParkingFacilityListModel::OpenNowRole:
        return facility.openNow ? QVariant(*facility.openNow) : QVariant();
    default:
        return {};
    }
}

} // namespace

ParkingFacilityListModel::ParkingFacilityListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int ParkingFacilityListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(visibleRows_.size());
}

QVariant ParkingFacilityListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const auto& facility = facilities_[visibleRows_[static_cast<std::size_t>(index.row())]];
    return facilityRoleValue(facility, role);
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
    refreshVisibleRows();
    endResetModel();
}

void ParkingFacilityListModel::setSearchText(const QString& text)
{
    const QString normalized = text.trimmed();
    if (normalized == searchText_)
        return;
    searchText_ = normalized;

    beginResetModel();
    refreshVisibleRows();
    endResetModel();
}

void ParkingFacilityListModel::refreshVisibleRows()
{
    visibleRows_.clear();
    for (std::size_t i = 0; i < facilities_.size(); ++i) {
        const ParkingFacility& facility = facilities_[i];
        const QString searchableText = QString::fromStdString(
            facility.name + " " + facility.id + " " + facility.status + " " + facility.usage);
        if (searchText_.isEmpty()
            || searchableText.contains(searchText_, Qt::CaseInsensitive)) {
            visibleRows_.push_back(i);
        }
    }
}

QVariantMap ParkingFacilityListModel::facilityData(const QString& id) const
{
    for (const ParkingFacility& facility : facilities_) {
        if (QString::fromStdString(facility.id) != id)
            continue;
        QVariantMap result;
        const auto roles = roleNames();
        for (auto it = roles.cbegin(); it != roles.cend(); ++it)
            result.insert(QString::fromUtf8(it.value()), facilityRoleValue(facility, it.key()));
        result.insert(QStringLiteral("isFacility"), true);
        return result;
    }
    return {};
}
