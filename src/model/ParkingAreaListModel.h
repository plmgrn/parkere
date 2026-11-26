#pragma once

/**
 * @file ParkingAreaListModel.h
 * @brief Declares the unfiltered Qt list Model for parking areas.
 */

#include "contract/ParkingTypes.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QVariantMap>
#include <optional>
#include <string>
#include <vector>

/**
 * @brief Stores all parking areas and their current occupancy estimates.
 * @note Data is stored as std types and converted to Qt types for the View.
 */
class ParkingAreaListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    /**
     * @brief Roles exposed to QML for each parking area.
     * @note Negative values represent unavailable data for capacity, score,
     *       confidence, and source time.
     */
    enum Role {
        AreaIdRole = Qt::UserRole + 1,
        NameRole,
        ZoneRole,
        PaymentTypeRole,   // int: 0 = Paid, 1 = ParkingDisc, 2 = Free, 3 = Unknown
        PaymentScheduleRole,
        CapacityRole,      // int, -1 if unknown
        MaximumStayRole,
        ScoreRole,         // int 0-100, -1 if there is no estimate
        LevelRole,         // int in OccupancyLevel order: 0 = Unknown ... 3 = LikelyFull
        ConfidenceRole,    // double 0-1, -1 if not computed
        SourceTimeRole,    // qint64 milliseconds since epoch, -1 if unknown
        PathRole,          // QVariantList of QGeoCoordinate, for MapPolygon
        CenterRole,        // QGeoCoordinate
        HelsinkiParkingClassRole,
        HelsinkiClassDescriptionRole,
        HelsinkiTypeRole,
        HelsinkiValidHoursRole,
        HelsinkiDurationRole,
        HelsinkiResidentPermitRole
    };

    /**
     * @brief Creates an empty parking-area Model.
     * @param parent The QObject parent.
     */
    explicit ParkingAreaListModel(QObject* parent = nullptr);

    /**
     * @brief Gets the number of source rows.
     * @param parent The parent index.
     * @return The top-level row count, or zero for a child index.
     */
    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;

    /**
     * @brief Gets a role value for a row.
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
     * @brief Replaces all parking areas and clears their estimates.
     * @param areas The new source areas.
     */
    void setAreas(const std::vector<ParkingArea>& areas);

    /**
     * @brief Updates the estimates associated with source areas.
     * @param estimates The estimates keyed by area identifier.
     */
    void setEstimates(const std::vector<OccupancyEstimate>& estimates);

    /**
     * @brief Sets the time used to evaluate time-dependent payment rules.
     * @param time The selected local time.
     */
    void setSelectedTime(const QDateTime& time);

    /**
     * @brief Gets identifiers for all source areas, including filtered-out rows.
     * @return The area identifiers.
     */
    [[nodiscard]] std::vector<std::string> areaIds() const;

    /**
     * @brief Checks whether the source Model contains an area.
     * @param areaId The parking-area identifier.
     * @return True when the area exists.
     */
    [[nodiscard]] bool contains(const QString& areaId) const;

    /**
     * @brief Gets a source area's values under the QML role names.
     * @param areaId The parking-area identifier.
     * @return The role map, or an empty map if the area is unknown.
     */
    [[nodiscard]] QVariantMap areaData(const QString& areaId) const;

signals:
    /** @brief Emitted when the source row count changes. */
    void countChanged();

private:
    /**
     * @brief Stores an area and its optional current estimate.
     */
    struct Row {
        ParkingArea area;
        std::optional<OccupancyEstimate> estimate;
    };

    /**
     * @brief Finds an area by its identifier.
     * @param areaId The parking-area identifier.
     * @return Its source row, or -1 if it is unknown.
     */
    [[nodiscard]] int indexOf(const QString& areaId) const;

    /**
     * @brief Converts a row and role into a Qt value.
     * @param row The source row.
     * @param role The requested role.
     * @return The role value.
     */
    [[nodiscard]] QVariant roleValue(const Row& row, int role) const;

    /**
     * @brief Gets the payment type effective at the selected time.
     * @param row The source row.
     * @return Its effective payment type.
     */
    [[nodiscard]] PaymentType paymentTypeFor(const Row& row) const;

    std::vector<Row> rows_;
    QDateTime selectedTime_;
};
