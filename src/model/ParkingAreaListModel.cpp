#include "model/ParkingAreaListModel.h"

#include <QGeoCoordinate>
#include <QVariantList>

#include <unordered_map>
#include <algorithm>

namespace {

QGeoCoordinate toGeoCoordinate(const parkere::geo::GeoPoint& point)
{
    return QGeoCoordinate(point.lat, point.lon);
}

} // namespace

ParkingAreaListModel::ParkingAreaListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int ParkingAreaListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(visibleRows_.size());
}

QVariant ParkingAreaListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    return roleValue(rows_[visibleRows_[static_cast<std::size_t>(index.row())]], role);
}

QHash<int, QByteArray> ParkingAreaListModel::roleNames() const
{
    return {
        {AreaIdRole, "areaId"},
        {NameRole, "name"},
        {ZoneRole, "zone"},
        {PaymentTypeRole, "paymentType"},
        {CapacityRole, "capacity"},
        {ScoreRole, "score"},
        {LevelRole, "level"},
        {PathRole, "polygonPath"},
        {CenterRole, "center"},
    };
}

void ParkingAreaListModel::setAreas(const std::vector<ParkingArea>& areas)
{
    const int oldCount = rowCount();

    beginResetModel();
    rows_.clear();
    for (const ParkingArea& area : areas)
        rows_.push_back({area, std::nullopt});
    visibleRows_.clear();
    refreshVisibleRows();
    endResetModel();

    if (rowCount() != oldCount)
        emit countChanged();
}

void ParkingAreaListModel::setEstimates(const std::vector<OccupancyEstimate>& estimates)
{
    if (rows_.empty())
        return;

    std::unordered_map<std::string, const OccupancyEstimate*> byId;
    for (const OccupancyEstimate& estimate : estimates)
        byId[estimate.areaId] = &estimate;

    // Areas without an estimate become Unknown
    for (Row& row : rows_) {
        const auto it = byId.find(row.area.polygon.id);
        row.estimate = it != byId.end() ? std::optional<OccupancyEstimate>(*it->second)
                                        : std::nullopt;
    }

    if (rowCount() > 0)
        emit dataChanged(index(0), index(rowCount() - 1), {ScoreRole, LevelRole});
}

std::vector<std::string> ParkingAreaListModel::areaIds() const
{
    std::vector<std::string> ids;
    ids.reserve(rows_.size());
    for (const Row& row : rows_)
        ids.push_back(row.area.polygon.id);
    return ids;
}

bool ParkingAreaListModel::contains(const QString& areaId) const
{
    return indexOf(areaId) >= 0;
}

QVariantMap ParkingAreaListModel::areaData(const QString& areaId) const
{
    const int i = indexOf(areaId);
    if (i < 0)
        return {};

    const Row& row = rows_[static_cast<std::size_t>(i)];
    QVariantMap result;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.cbegin(); it != roles.cend(); ++it)
        result.insert(QString::fromUtf8(it.value()), roleValue(row, it.key()));
    return result;
}

int ParkingAreaListModel::indexOf(const QString& areaId) const
{
    const std::string id = areaId.toStdString();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        if (rows_[i].area.polygon.id == id)
            return static_cast<int>(i);
    }
    return -1;
}

QVariant ParkingAreaListModel::roleValue(const Row& row, int role) const
{
    const ParkingArea& area = row.area;

    switch (role) {
    case AreaIdRole:
        return QString::fromStdString(area.polygon.id);
    case NameRole:
        return QString::fromStdString(area.name);
    case ZoneRole:
        return QString::fromStdString(area.zone);
    case PaymentTypeRole:
        return static_cast<int>(area.paymentType);
    case CapacityRole:
        return area.polygon.capacity ? static_cast<int>(*area.polygon.capacity) : -1;
    case ScoreRole:
        return row.estimate ? row.estimate->score : -1;
    case LevelRole:
        return static_cast<int>(row.estimate ? row.estimate->level : OccupancyLevel::Unknown);
    case PathRole: {
        QVariantList path;
        for (const parkere::geo::GeoPoint& point : area.polygon.vertices)
            path.append(QVariant::fromValue(toGeoCoordinate(point)));
        return path;
    }
    case CenterRole:
        return QVariant::fromValue(toGeoCoordinate(area.polygon.centroid));
    default:
        return {};
    }
}

QStringList ParkingAreaListModel::zoneOptions() const
{
    return zoneOptions_;
}

void ParkingAreaListModel::setSearchText(const QString& text)
{
    const QString normalized = text.trimmed();
    if (normalized == searchText_)
        return;
    searchText_ = normalized;

    const int oldCount = rowCount();
    beginResetModel();
    refreshVisibleRows();
    endResetModel();
    if (rowCount() != oldCount)
        emit countChanged();
}

void ParkingAreaListModel::setZoneFilter(const QString& zone)
{
    const QString normalized =
        zone.isEmpty() || zone == "All zones" ? QString() : zone.trimmed();
    if (normalized == zoneFilter_)
        return;
    zoneFilter_ = normalized;

    const int oldCount = rowCount();
    beginResetModel();
    refreshVisibleRows();
    endResetModel();
    if (rowCount() != oldCount)
        emit countChanged();
}

void ParkingAreaListModel::setPaymentTypeFilter(int paymentType)
{
    if (paymentType == paymentTypeFilter_)
        return;
    paymentTypeFilter_ = paymentType;

    const int oldCount = rowCount();
    beginResetModel();
    refreshVisibleRows();
    endResetModel();
    if (rowCount() != oldCount)
        emit countChanged();
}

void ParkingAreaListModel::refreshVisibleRows()
{
    visibleRows_.clear();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        if (rowMatchesFilters(rows_[i]))
            visibleRows_.push_back(i);
    }

    QStringList zones;
    for (const Row& row : rows_) {
        const QString zone = QString::fromStdString(row.area.zone).trimmed();
        if (!zone.isEmpty() && !zones.contains(zone))
            zones.append(zone);
    }
    std::sort(zones.begin(), zones.end(),
              [](const QString& first, const QString& second) {
                  return first.toLower() < second.toLower();
              });
    zones.prepend("All zones");
    if (zones != zoneOptions_) {
        zoneOptions_ = zones;
        emit zoneOptionsChanged();
    }

    if (!zoneFilter_.isEmpty() && !zoneOptions_.contains(zoneFilter_)) {
        zoneFilter_.clear();
        visibleRows_.clear();
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            if (rowMatchesFilters(rows_[i]))
                visibleRows_.push_back(i);
        }
    }
}

bool ParkingAreaListModel::rowMatchesFilters(const Row& row) const
{
    const QString name = QString::fromStdString(row.area.name);
    const QString areaId = QString::fromStdString(row.area.polygon.id);
    const QString zone = QString::fromStdString(row.area.zone);

    if (!searchText_.isEmpty()) {
        const QString haystack =
            (name + " " + areaId + " " + zone).toLower();
        if (!haystack.contains(searchText_.toLower()))
            return false;
    }

    if (!zoneFilter_.isEmpty() && zone != zoneFilter_)
        return false;

    if (paymentTypeFilter_ >= 0 &&
        static_cast<int>(row.area.paymentType) != paymentTypeFilter_)
        return false;

    return true;
}
