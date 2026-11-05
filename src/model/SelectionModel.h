#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QVariantMap>

// The selected parking area and the selected date and time.
class SelectionModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString selectedAreaId READ selectedAreaId NOTIFY selectedAreaChanged)
    Q_PROPERTY(QVariantMap selectedArea READ selectedArea NOTIFY selectedAreaChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectedAreaChanged)
    Q_PROPERTY(QDateTime selectedTime READ selectedTime NOTIFY selectedTimeChanged)

public:
    explicit SelectionModel(QObject* parent = nullptr);

    QString selectedAreaId() const;
    QVariantMap selectedArea() const;   // Same fields as ParkingAreaListModel roles
    bool hasSelection() const;
    QDateTime selectedTime() const;

    // Used by the Controller
    void setSelectedArea(const QString& areaId, const QVariantMap& data);
    void clearSelection();
    void setSelectedTime(const QDateTime& time);

signals:
    void selectedAreaChanged();
    void selectedTimeChanged();

private:
    QString selectedAreaId_;
    QVariantMap selectedArea_;
    QDateTime selectedTime_;
};
