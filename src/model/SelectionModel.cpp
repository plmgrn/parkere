/**
 * @file SelectionModel.cpp
 * @brief Implements selected-area and selected-time state.
 */

#include "model/SelectionModel.h"
#include "model/ParkingAreaListModel.h"
#include "model/ParkingFacilityListModel.h"

SelectionModel::SelectionModel(QObject* parent)
    : QObject(parent)
{
}

QString SelectionModel::selectedAreaId() const
{
    return selectedAreaId_;
}

QVariantMap SelectionModel::selectedArea() const
{
    return selectedArea_;
}

bool SelectionModel::hasSelection() const
{
    return !selectedAreaId_.isEmpty();
}

QDateTime SelectionModel::selectedTime() const
{
    return selectedTime_;
}

void SelectionModel::selectArea(const QString& areaId, const ParkingAreaListModel& areas)
{
    const QVariantMap data = areas.areaData(areaId);
    if (data.isEmpty()) {
        clearSelection();
        return;
    }
    setSelection(areaId, data, SelectionKind::Area);
}

void SelectionModel::selectFacility(const QString& facilityId,
                                    const ParkingFacilityListModel& facilities)
{
    const QVariantMap data = facilities.facilityData(facilityId);
    if (data.isEmpty()) {
        clearSelection();
        return;
    }
    setSelection(facilityId, data, SelectionKind::Facility);
}

bool SelectionModel::isFacility() const
{
    return kind_ == SelectionKind::Facility;
}

void SelectionModel::setSelection(const QString& id, const QVariantMap& data, SelectionKind kind)
{
    if (id == selectedAreaId_ && data == selectedArea_ && kind == kind_)
        return;
    selectedAreaId_ = id;
    selectedArea_ = data;
    kind_ = kind;
    emit selectedAreaChanged();
}

void SelectionModel::clearSelection()
{
    setSelection(QString(), QVariantMap(), SelectionKind::None);
}

void SelectionModel::setSelectedTime(const QDateTime& time)
{
    if (time == selectedTime_)
        return;
    selectedTime_ = time;
    emit selectedTimeChanged();
}
