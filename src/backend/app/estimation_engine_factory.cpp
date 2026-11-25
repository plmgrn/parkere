#include "backend/app/estimation_engine_factory.hpp"

#include <chrono>
#include <memory>

namespace parkere::backend {

Result<EstimationEngine> createDefaultEstimationEngine(
    const SensorPolygonWeights& weights,
    const std::vector<ParkingPolygon>& polygons,
    EngineConfig config) {
    const BaselineTable baselineTable{std::vector<ResidentChange>{}};
    const auto baseline = ProfileBaselineModel::create(
        baselineTable, std::chrono::hours{1}, config.binLength, BaselineInterpolation::Step);
    if (!baseline.ok())
        return *baseline.error();

    return EstimationEngine::create(
        std::make_shared<RateToCountNormalizer>(), *baseline.value(),
        std::make_shared<AccumulatingEstimator>(), weights, polygons, config,
        std::make_shared<InMemoryLastGoodFlowStore>());
}

} // namespace parkere::backend
