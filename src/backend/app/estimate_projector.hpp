#pragma once

#include <vector>

#include "backend/history/occupancy_snapshot.hpp"

namespace parkere::backend {

/**
 * @brief Converts math output (PolygonEstimate) into the UI-neutral BinSnapshot.
 *
 * Owns the score definition. Keep it isolated, the meaning of the score is still
 * an open decision (see COPILOT_TASKS.md, "Open decisions").
 */
class EstimateProjector {
public:
    /**
     * @param estimates per-polygon engine output of one step
     * @param polygons polygons providing the capacity used for the score
     * @return snapshot with predicted=false. Polygons with missing or zero capacity get an empty score.
     */
    BinSnapshot project(const std::vector<PolygonEstimate>& estimates,
                        const std::vector<ParkingPolygon>& polygons) const;
};

} // namespace parkere::backend
