#pragma once

#include "backend/common/existing_types.hpp"

#include <cstddef>
#include <vector>

namespace parkere::backend {

struct HistoricalReplayResult {
    StepResult lastStep;
    bool usedProfiles{false};
    std::size_t binsWithMissingInputs{0};
};

Result<HistoricalReplayResult> replayHistorical(
    const std::vector<StepInput>& steps,
    const std::vector<ParkingPolygon>& polygons,
    const SensorPolygonWeights& weights,
    EngineConfig config);

} // namespace parkere::backend
