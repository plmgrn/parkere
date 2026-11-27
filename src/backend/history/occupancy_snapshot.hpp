#pragma once

/**
 * @file occupancy_snapshot.hpp
 * @brief Defines backend snapshots of estimated occupancy and traffic.
 */

#include <optional>
#include <string>
#include <vector>

#include "backend/common/time_types.hpp"
#include "domain/parking/parking_ids.hpp"

namespace parkere::backend {

/**
 * @brief UI-neutral estimate of one polygon for one bin.
 *
 * Deliberately NOT the UI's OccupancyEstimate, so the history store has no
 * dependency on the UI contract. ParkereAPI converts at the very edge.
 */
struct PolygonOccupancy {
    /** @policy Refers to the canonical identifier defined by ParkingAreaId. */
    parkere::parking::ParkingAreaId polygonId;
    std::optional<double> score;           //0..100, empty means Unknown (e.g. capacity missing)
    bool imputed{false};                   //true if inputs were carried or inflated by the engine
    double trafficVolume{0.0};             //estimated area-attributed arrivals and departures, vehicles per hour
};

/** @brief Valid measured flow for one sensor direction and one bin. */
struct SensorTraffic {
    /** @policy Pairs with direction to identify SensorPolygonWeights::SensorKey. */
    std::string sensorId;
    int direction{0};
    double volume{0.0};                     //vehicles per hour
};

/**
 * @brief All polygon estimates of a single time bin.
 */
struct BinSnapshot {
    TimeBin bin;                           //bin that the estimates describe
    std::vector<PolygonOccupancy> polygons;
    std::vector<SensorTraffic> traffic;
};

} // namespace parkere::backend
