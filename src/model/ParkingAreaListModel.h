#pragma once

#include "model/ParkingTypes.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QVariantMap>
#include <QStringList>

#include <optional>
#include <string>
#include <vector>

// All parking areas with their current occupancy estimates.
// Data is stored as std:: types and converted to Qt types only for the View.
class ParkingAreaListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QStringList zoneOptions READ zoneOptions NOTIFY zoneOptionsChanged)

public:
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

    explicit ParkingAreaListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Used by the Controller
    void setAreas(const std::vector<ParkingArea>& areas);
    void setEstimates(const std::vector<OccupancyEstimate>& estimates);
    void setSelectedTime(const QDateTime& time);
    std::vector<std::string> areaIds() const;
    bool contains(const QString& areaId) const;
    QVariantMap areaData(const QString& areaId) const;  // Same fields as the roles
    QStringList zoneOptions() const;

    Q_INVOKABLE void setSearchText(const QString& text);
    Q_INVOKABLE void setZoneFilter(const QString& zone);
    Q_INVOKABLE void setPaymentTypeFilter(int paymentType);

signals:
    void countChanged();
    void zoneOptionsChanged();

private:
    struct Row {
        ParkingArea area;
        std::optional<OccupancyEstimate> estimate;
    };

    int indexOf(const QString& areaId) const;
    QVariant roleValue(const Row& row, int role) const;
    PaymentType paymentTypeFor(const Row& row) const;
    void refreshVisibleRows();
    bool rowMatchesFilters(const Row& row) const;

    std::vector<Row> rows_;
    std::vector<std::size_t> visibleRows_;
    QString searchText_;
    QString zoneFilter_;
    int paymentTypeFilter_ = -1;
    QStringList zoneOptions_;
    QDateTime selectedTime_;
};
