#pragma once

#include <optional>
#include <vector>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief UI-neutral estimate of one polygon for one bin.
 *
 * Deliberately NOT the UI's OccupancyEstimate, so the history store has no
 * dependency on the UI contract. ParkereAPI converts at the very edge.
 */
struct PolygonOccupancy {
    PolygonId polygonId{};                 //matches ParkingPolygon id
    std::optional<double> score;           //0..100, empty means Unknown (e.g. capacity missing)
    double demandMean{0.0};                //mean of parked demand, in vehicles
    double demandVariance{0.0};            //variance of parked demand, kept for uncertainty display
    bool imputed{false};                   //true if inputs were carried or inflated by the engine
    double trafficVolume{0.0};             //estimated area-attributed arrivals and departures, vehicles per hour
    double profileShare{0.0};              //share of input weight supplied by representative profiles
};

/** @brief Valid measured flow for one sensor direction and one bin. */
struct SensorTraffic {
    std::string sensorId;
    int direction{0};
    double volume{0.0};                     //vehicles per hour
};

/**
 * @brief All polygon estimates of a single time bin.
 */
struct BinSnapshot {
    TimeBin bin;                           //bin that the estimates describe
    bool predicted{false};                 //true for baseline-only (future) values, false for engine output
    std::vector<PolygonOccupancy> polygons;
    std::vector<SensorTraffic> traffic;
};

} // namespace parkere::backend
