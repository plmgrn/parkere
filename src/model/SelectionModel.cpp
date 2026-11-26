/**
 * @file SelectionModel.cpp
 * @brief Implements selected-area and selected-time state.
 */

#include "model/SelectionModel.h"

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

void SelectionModel::setSelectedArea(const QString& areaId, const QVariantMap& data)
{
    if (areaId == selectedAreaId_ && data == selectedArea_)
        return;
    selectedAreaId_ = areaId;
    selectedArea_ = data;
    emit selectedAreaChanged();
}

void SelectionModel::clearSelection()
{
    setSelectedArea(QString(), QVariantMap());
}

void SelectionModel::setSelectedTime(const QDateTime& time)
{
    if (time == selectedTime_)
        return;
    selectedTime_ = time;
    emit selectedTimeChanged();
}
