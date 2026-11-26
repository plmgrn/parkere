/**
 * @file ParkingAreaFilterModel.cpp
 * @brief Implements parking-area filtering for the map and list Views.
 */

#include "model/ParkingAreaFilterModel.h"

#include "model/ParkingAreaListModel.h"

#include <algorithm>

/**
 * @brief Creates a filter Model for the given source Model.
 * @param sourceModel The unfiltered parking area Model.
 * @param parent The QObject parent.
 */
ParkingAreaFilterModel::ParkingAreaFilterModel(ParkingAreaListModel& sourceModel,
                                               QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setSourceModel(&sourceModel);
    connect(this, &QAbstractItemModel::rowsInserted,
            this, &ParkingAreaFilterModel::updateCount);
    connect(this, &QAbstractItemModel::rowsRemoved,
            this, &ParkingAreaFilterModel::updateCount);
    connect(this, &QAbstractItemModel::modelReset,
            this, &ParkingAreaFilterModel::updateCount);

    connect(&sourceModel, &QAbstractItemModel::modelReset,
            this, &ParkingAreaFilterModel::refreshZoneOptions);
    refreshZoneOptions();
}

/**
 * @brief Gets the number of visible parking areas.
 * @return The visible row count.
 */
int ParkingAreaFilterModel::count() const
{
    return rowCount();
}

/**
 * @brief Gets the available parking-zone options.
 * @return The sorted zone labels, including "All zones".
 */
QStringList ParkingAreaFilterModel::zoneOptions() const
{
    return zoneOptions_;
}

/**
 * @brief Sets the text filter.
 * @param text Text matched against area names, IDs, and zones.
 */
void ParkingAreaFilterModel::setSearchText(const QString& text)
{
    const QString normalized = text.trimmed();
    if (normalized == searchText_)
        return;
    updateFilters(normalized, zoneFilter_, paymentTypeFilter_);
}

/**
 * @brief Sets the zone filter.
 * @param zone A zone label or "All zones" to disable zone filtering.
 */
void ParkingAreaFilterModel::setZoneFilter(const QString& zone)
{
    const QString normalized =
        zone.isEmpty() || zone == "All zones" ? QString() : zone.trimmed();
    const QString validZone =
        !normalized.isEmpty() && !zoneOptions_.contains(normalized) ? QString() : normalized;
    updateFilters(searchText_, validZone, paymentTypeFilter_);
}

/**
 * @brief Sets the payment-type filter.
 * @param paymentType The PaymentType value, or a negative value for all types.
 */
void ParkingAreaFilterModel::setPaymentTypeFilter(int paymentType)
{
    updateFilters(searchText_, zoneFilter_, paymentType);
}

/**
 * @brief Determines whether a source row passes the active filters.
 * @param sourceRow The row in the source model.
 * @param sourceParent The source row's parent index.
 * @return True when the row matches every active filter.
 */
bool ParkingAreaFilterModel::filterAcceptsRow(int sourceRow,
                                              const QModelIndex& sourceParent) const
{
    if (sourceModel() == nullptr)
        return false;

    const QModelIndex sourceIndex = sourceModel()->index(sourceRow, 0, sourceParent);
    const QString name =
        sourceModel()->data(sourceIndex, ParkingAreaListModel::NameRole).toString();
    const QString areaId =
        sourceModel()->data(sourceIndex, ParkingAreaListModel::AreaIdRole).toString();
    const QString zone =
        sourceModel()->data(sourceIndex, ParkingAreaListModel::ZoneRole).toString();

    if (!searchText_.isEmpty()) {
        const QString haystack = (name + " " + areaId + " " + zone).toLower();
        if (!haystack.contains(searchText_.toLower()))
            return false;
    }

    if (!zoneFilter_.isEmpty() && zone != zoneFilter_)
        return false;

    if (paymentTypeFilter_ >= 0
        && sourceModel()->data(sourceIndex, ParkingAreaListModel::PaymentTypeRole).toInt()
            != paymentTypeFilter_) {
        return false;
    }

    return true;
}

/**
 * @brief Rebuilds the zone options after the source model changes.
 */
void ParkingAreaFilterModel::refreshZoneOptions()
{
    QStringList zones;
    if (sourceModel() != nullptr) {
        for (int row = 0; row < sourceModel()->rowCount(); ++row) {
            const QString zone =
                sourceModel()->data(sourceModel()->index(row, 0),
                                    ParkingAreaListModel::ZoneRole).toString().trimmed();
            if (!zone.isEmpty() && !zones.contains(zone))
                zones.append(zone);
        }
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
        updateFilters(searchText_, QString(), paymentTypeFilter_);
    }
}

/**
 * @brief Replaces the active filters and refreshes the proxy.
 * @param searchText The normalized search text.
 * @param zoneFilter The selected zone, or empty for all zones.
 * @param paymentTypeFilter The selected payment type, or a negative value.
 */
void ParkingAreaFilterModel::updateFilters(const QString& searchText,
                                           const QString& zoneFilter,
                                           int paymentTypeFilter)
{
    if (searchText_ == searchText && zoneFilter_ == zoneFilter
        && paymentTypeFilter_ == paymentTypeFilter) {
        return;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
#endif
    searchText_ = searchText;
    zoneFilter_ = zoneFilter;
    paymentTypeFilter_ = paymentTypeFilter;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateFilter();
#endif
    updateCount();
}

/**
 * @brief Emits countChanged when the visible row count differs.
 */
void ParkingAreaFilterModel::updateCount()
{
    const int currentCount = rowCount();
    if (currentCount == lastCount_)
        return;
    lastCount_ = currentCount;
    emit countChanged();
}
