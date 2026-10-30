#pragma once

#include "attribution/sensor_polygon_weights.hpp"
#include "baseline/i_baseline_model.hpp"
#include "common/result.hpp"
#include "engine/engine_config.hpp"
#include "engine/step_input.hpp"
#include "engine/step_result.hpp"
#include "estimation/i_state_estimator.hpp"
#include "domain/parking/parking_polygon.hpp"
#include "traffic/i_flow_normalizer.hpp"

#include <memory>
#include <vector>

namespace parkere::math::engine {

/** Computes per-polygon estimates without retaining state between calls. */
class EstimationEngine {
public:
    /**
     * Creates an engine from strategies and immutable domain inputs.
     * @param normalizer Converts input rates into counts.
     * @param baselineModel Supplies resident-change estimates.
     * @param stateEstimator Advances each polygon's cumulative state.
     * @param weights Precomputed sensor-to-polygon weights.
     * @param polygons The ordered parking polygons handled by the engine.
     * @param config The time-bin and daily-reset configuration.
     */
    EstimationEngine(
        std::shared_ptr<const traffic::IFlowNormalizer> normalizer,
        std::shared_ptr<const baseline::IBaselineModel> baselineModel,
        std::shared_ptr<const estimation::IStateEstimator> stateEstimator,
        attribution::SensorPolygonWeights weights,
        std::vector<parkere::parking::ParkingPolygon> polygons,
        EngineConfig config);

    /**
     * Runs one pure step, returning an error for invalid state or strategy failures.
     * @param input The measurements and time classification for this step.
     * @param state The caller-supplied previous state.
     * @return The next state and polygon estimates, or an error.
     */
    [[nodiscard]] common::Result<StepResult> step(
        const StepInput& input,
        const EngineState& state) const;

private:
    std::shared_ptr<const traffic::IFlowNormalizer> normalizer_;
    std::shared_ptr<const baseline::IBaselineModel> baselineModel_;
    std::shared_ptr<const estimation::IStateEstimator> stateEstimator_;
    attribution::SensorPolygonWeights weights_;
    std::vector<parkere::parking::ParkingPolygon> polygons_;
    EngineConfig config_;
};

}  // namespace parkere::math::engine
