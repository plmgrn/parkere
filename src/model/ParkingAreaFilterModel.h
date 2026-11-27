#pragma once

/**
 * @file ParkingAreaFilterModel.h
 * @brief Filters parking areas for the map and list Views.
 */

#include <QSortFilterProxyModel>
#include <QStringList>

class ParkingAreaListModel;

/**
 * @brief Filters parking areas by text, zone, and payment type.
 * @note The source model remains unfiltered for Controller lookups.
 * @policy Borrows the source Model; it must outlive this proxy Model.
 */
class ParkingAreaFilterModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QStringList zoneOptions READ zoneOptions NOTIFY zoneOptionsChanged)

public:
    /**
     * @brief Creates a filter Model for the given source Model.
     * @param sourceModel The unfiltered parking-area Model.
     * @param parent The QObject parent.
     */
    explicit ParkingAreaFilterModel(ParkingAreaListModel& sourceModel,
                                    QObject* parent = nullptr);

    /**
     * @brief Gets the number of visible parking areas.
     * @return The visible row count.
     */
    [[nodiscard]] int count() const;

    /**
     * @brief Gets the available parking-zone options.
     * @return The sorted zone labels, including "All zones".
     */
    [[nodiscard]] QStringList zoneOptions() const;

    /**
     * @brief Sets the text filter.
     * @param text Text matched against area names, IDs, and zones.
     */
    Q_INVOKABLE void setSearchText(const QString& text);

    /**
     * @brief Sets the zone filter.
     * @param zone A zone label or "All zones" to disable zone filtering.
     */
    Q_INVOKABLE void setZoneFilter(const QString& zone);

    /**
     * @brief Sets the payment-type filter.
     * @param paymentType The PaymentType value, or a negative value for all types.
     */
    Q_INVOKABLE void setPaymentTypeFilter(int paymentType);

signals:
    /** @brief Emitted when the number of visible areas changes. */
    void countChanged();

    /** @brief Emitted when the available zone options change. */
    void zoneOptionsChanged();

protected:
    /**
     * @brief Determines whether a source row passes the active filters.
     * @param sourceRow The row in the source model.
     * @param sourceParent The source row's parent index.
     * @return True when the row matches every active filter.
     */
    [[nodiscard]] bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    /** @brief Rebuilds the zone options after the source model changes. */
    void refreshZoneOptions();

    /**
     * @brief Replaces the active filters and refreshes the proxy.
     * @param searchText The normalized search text.
     * @param zoneFilter The selected zone, or empty for all zones.
     * @param paymentTypeFilter The selected payment type, or a negative value.
     */
    void updateFilters(const QString& searchText,
                       const QString& zoneFilter,
                       int paymentTypeFilter);

    /** @brief Emits countChanged when the visible row count differs. */
    void updateCount();

    QString searchText_;
    QString zoneFilter_;
    int paymentTypeFilter_ = -1;
    QStringList zoneOptions_;
    int lastCount_ = 0;
};
