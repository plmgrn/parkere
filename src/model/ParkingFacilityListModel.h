#pragma once

#include "model/ParkingFacility.h"

#include <QAbstractListModel>
#include <QVariantMap>
#include <vector>

class ParkingFacilityListModel : public QAbstractListModel {
    Q_OBJECT
public:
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

    explicit ParkingFacilityListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setFacilities(const std::vector<ParkingFacility>& facilities);
    Q_INVOKABLE void setSearchText(const QString& text);
    QVariantMap facilityData(const QString& id) const;

private:
    void refreshVisibleRows();

    std::vector<ParkingFacility> facilities_;
    std::vector<std::size_t> visibleRows_;
    QString searchText_;
};
