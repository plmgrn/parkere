#pragma once

#include "backend/common/existing_types.hpp"

#include <vector>

namespace parkere::backend {

Result<EstimationEngine> createDefaultEstimationEngine(
    const SensorPolygonWeights& weights,
    const std::vector<ParkingPolygon>& polygons,
    EngineConfig config);

} // namespace parkere::backend
