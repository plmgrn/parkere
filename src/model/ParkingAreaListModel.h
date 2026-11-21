#pragma once

#include "model/ParkingTypes.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QVariantMap>

#include <optional>
#include <string>
#include <vector>

// All parking areas with their current occupancy estimates.
// Data is stored as std:: types and converted to Qt types only for the View.
class ParkingAreaListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role {
        AreaIdRole = Qt::UserRole + 1,
        NameRole,
        ZoneRole,
        PaymentTypeRole,   // int: 0 = Paid, 1 = ParkingDisc, 2 = Free, 3 = Unknown
        PaymentScheduleRole,
        CapacityRole,      // int, -1 if unknown
        ScoreRole,         // int 0-100, -1 if there is no estimate
        LevelRole,         // int in OccupancyLevel order: 0 = Unknown ... 3 = LikelyFull
        ConfidenceRole,    // double 0-1, -1 if not computed
        SourceTimeRole,    // qint64 milliseconds since epoch, -1 if unknown
        PathRole,          // QVariantList of QGeoCoordinate, for MapPolygon
        CenterRole         // QGeoCoordinate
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

signals:
    void countChanged();

private:
    struct Row {
        ParkingArea area;
        std::optional<OccupancyEstimate> estimate;
    };

    int indexOf(const QString& areaId) const;
    QVariant roleValue(const Row& row, int role) const;

    std::vector<Row> rows_;
    QDateTime selectedTime_;
};
