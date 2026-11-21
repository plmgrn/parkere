#include "model/ParkingAreaListModel.h"

#include <QGeoCoordinate>
#include <QVariantList>

#include <chrono>
#include <unordered_map>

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
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant ParkingAreaListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    return roleValue(rows_[static_cast<std::size_t>(index.row())], role);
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
        {ConfidenceRole, "confidence"},
        {SourceTimeRole, "sourceTime"},
        {PathRole, "path"},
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

    emit dataChanged(index(0), index(rowCount() - 1),
                     {ScoreRole, LevelRole, ConfidenceRole, SourceTimeRole});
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
    case ConfidenceRole:
        return row.estimate && row.estimate->confidence
            ? *row.estimate->confidence
            : -1.0;
    case SourceTimeRole:
        if (!row.estimate || !row.estimate->sourceTime)
            return -1;
        return static_cast<qlonglong>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                row.estimate->sourceTime->time_since_epoch()).count());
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
