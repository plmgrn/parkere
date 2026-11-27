#pragma once

/**
 * @file SelectionModel.h
 * @brief Declares the Model for the selected area and time.
 */

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QVariantMap>

class ParkingAreaListModel;
class ParkingFacilityListModel;

/**
 * @brief Stores the selected parking area and date/time for the View.
 */
class SelectionModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString selectedAreaId READ selectedAreaId NOTIFY selectedAreaChanged)
    Q_PROPERTY(QVariantMap selectedArea READ selectedArea NOTIFY selectedAreaChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectedAreaChanged)
    Q_PROPERTY(QDateTime selectedTime READ selectedTime NOTIFY selectedTimeChanged)

public:
    /**
     * @brief Creates an empty selection Model.
     * @param parent The QObject parent.
     */
    explicit SelectionModel(QObject* parent = nullptr);

    /**
     * @brief Gets the selected area's identifier.
     * @return The identifier, or an empty string when nothing is selected.
     */
    [[nodiscard]] QString selectedAreaId() const;

    /**
     * @brief Gets the selected area's QML role map.
     * @return The area or facility values.
     */
    [[nodiscard]] QVariantMap selectedArea() const;   // Same fields as ParkingAreaListModel roles

    /**
     * @brief Checks whether an area or facility is selected.
     * @return True when the selection identifier is nonempty.
     */
    [[nodiscard]] bool hasSelection() const;

    /**
     * @brief Gets the selected time.
     * @return The selected date and time.
     */
    [[nodiscard]] QDateTime selectedTime() const;

    /** @brief Selects an area from the source Model, or clears an unknown selection. */
    void selectArea(const QString& areaId, const ParkingAreaListModel& areas);

    /** @brief Selects a facility from the source Model, or clears an unknown selection. */
    void selectFacility(const QString& facilityId, const ParkingFacilityListModel& facilities);

    /** @brief Reports whether the current selection is a facility. */
    [[nodiscard]] bool isFacility() const;

    /**
     * @brief Clears the selected area.
     */
    void clearSelection();

    /**
     * @brief Updates the selected time.
     * @param time The selected date and time.
     */
    void setSelectedTime(const QDateTime& time);

signals:
    /** @brief Emitted when the selected area or its values change. */
    void selectedAreaChanged();

    /** @brief Emitted when the selected time changes. */
    void selectedTimeChanged();

private:
    enum class SelectionKind { None, Area, Facility };

    void setSelection(const QString& id, const QVariantMap& data, SelectionKind kind);

    QString selectedAreaId_;
    QVariantMap selectedArea_;
    QDateTime selectedTime_;
    SelectionKind kind_{SelectionKind::None};
};
