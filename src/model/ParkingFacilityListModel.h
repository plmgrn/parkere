#pragma once

/**
 * @file ParkingFacilityListModel.h
 * @brief Declares the Qt list Model for parking facilities.
 */

#include "contract/ParkingFacility.h"

#include <QAbstractListModel>
#include <QVariantMap>
#include <vector>

/**
 * @brief Exposes parking-facility data as a Qt list Model.
 */
class ParkingFacilityListModel : public QAbstractListModel {
    Q_OBJECT
public:
    /**
     * @brief Roles exposed to QML for each facility.
     */
    enum Role {
        FacilityIdRole = Qt::UserRole + 1,
        NameRole,
        PositionRole,
        StatusRole,
        CapacityRole,
        SpacesAvailableRole,
        ReportedCapacityRole,
        UtilizationTimeRole,
        UsageRole,
        OpenNowRole
    };

    /**
     * @brief Creates an empty facility Model.
     * @param parent The QObject parent.
     */
    explicit ParkingFacilityListModel(QObject* parent = nullptr);

    /**
     * @brief Gets the number of facilities.
     * @param parent The parent index.
     * @return The top-level row count, or zero for a child index.
     */
    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;

    /**
     * @brief Gets a role value for a facility row.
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
     * @brief Replaces facility data and validates availability timestamps.
     * @param facilities The new facilities.
     */
    void setFacilities(const std::vector<ParkingFacility>& facilities);
    Q_INVOKABLE void setSearchText(const QString& text);

    /**
     * @brief Gets a facility's values under the QML role names.
     * @param id The facility identifier.
     * @return The role map, or an empty map if the facility is unknown.
     */
    [[nodiscard]] QVariantMap facilityData(const QString& id) const;

private:
    void refreshVisibleRows();

    std::vector<ParkingFacility> facilities_;
    std::vector<std::size_t> visibleRows_;
    QString searchText_;
};
