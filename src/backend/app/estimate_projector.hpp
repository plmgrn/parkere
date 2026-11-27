#pragma once

/**
 * @file estimate_projector.hpp
 * @brief Declares conversion from math estimates to backend snapshots.
 */

#include <vector>

#include "../common/parking_types.hpp"
#include "history/occupancy_snapshot.hpp"
#include "estimation/polygon_estimate.hpp"

namespace parkere::backend {

/**
 * @brief Converts math output (PolygonEstimate) into the UI-neutral BinSnapshot.
 *
 * Uses the agreed default score: mean demand as a share of capacity. The domain
 * interpretation of that score remains unconfirmed.
 * @owner This class defines the current demand-to-capacity score projection.
 * @unverified The domain meaning of the projected score is not confirmed.
 */
class EstimateProjector {
public:
    /**
     * @brief Projects one step of math estimates into a backend snapshot.
     * @param estimates Per-polygon engine output of one step.
     * @param polygons Polygons providing the capacity used for the score.
     * @return Snapshot whose polygons with missing or zero capacity have no score.
     * @policy Keep the current score projection here until its domain meaning is confirmed.
     */
    [[nodiscard]] BinSnapshot project(
        const std::vector<::parkere::math::estimation::PolygonEstimate>& estimates,
        const std::vector<ParkingPolygon>& polygons) const;
};

} // namespace parkere::backend
