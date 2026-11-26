/**
 * @file MapLayersModel.cpp
 * @brief Implements map-layer visibility state.
 */

#include "model/MapLayersModel.h"

MapLayersModel::MapLayersModel(QObject* parent)
    : QObject(parent)
{
}

bool MapLayersModel::trafficVisible() const
{
    return trafficVisible_;
}

void MapLayersModel::setTrafficVisible(bool visible)
{
    if (visible == trafficVisible_)
        return;
    trafficVisible_ = visible;
    emit trafficVisibleChanged();
}
