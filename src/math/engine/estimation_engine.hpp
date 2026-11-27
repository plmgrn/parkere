#pragma once

/**
 * @file estimation_engine.hpp
 * @brief Declares the per-bin parking occupancy estimation orchestrator.
 */

#include "attribution/sensor_polygon_weights.hpp"
#include "baseline/i_baseline_model.hpp"
#include "common/result.hpp"
#include "engine/engine_config.hpp"
#include "engine/imputation_policy.hpp"
#include "engine/last_good_flow_store.hpp"
#include "engine/step_input.hpp"
#include "engine/step_result.hpp"
#include "estimation/i_state_estimator.hpp"
#include "domain/parking/parking_polygon.hpp"
#include "traffic/rate_to_count_normalizer.hpp"

#include <memory>
#include <vector>

namespace parkere::math::engine {

/**
 * @brief Computes per-polygon estimates using injected last-good flow state.
 * @policy Shared-pointer dependencies remain shared-owned by the engine.
 */
class EstimationEngine {
public:
    /**
     * @brief Creates an engine after validating dependencies and imputation policy.
     * @param normalizer Converts input rates into counts.
     * @param baselineModel Supplies resident-change estimates.
     * @param stateEstimator Advances each polygon's cumulative state.
     * @param weights Precomputed sensor-to-polygon weights.
     * @param polygons The ordered parking polygons handled by the engine.
     * @param config The time-bin and daily-reset configuration.
     * @param flowStore Injected storage for last-good observations.
     * @param policy The carry-forward and variance-inflation policy.
     * @return A configured engine or InvalidArgument for a null dependency or invalid policy.
     */
    [[nodiscard]] static common::Result<EstimationEngine> create(
        std::shared_ptr<const traffic::RateToCountNormalizer> normalizer,
        std::shared_ptr<const baseline::IBaselineModel> baselineModel,
        std::shared_ptr<const estimation::IStateEstimator> stateEstimator,
        attribution::SensorPolygonWeights weights,
        std::vector<parkere::parking::ParkingPolygon> polygons,
        EngineConfig config,
        std::shared_ptr<ILastGoodFlowStore> flowStore,
        ImputationPolicy policy = {});

    /**
     * @brief Runs one bin and records good observations after successful estimation.
     * @param input The measurements and time classification for this step.
     * @param state The caller-supplied previous state.
     * @return The next state and polygon estimates, or an error.
     */
    [[nodiscard]] common::Result<StepResult> step(
        const StepInput& input,
        const EngineState& state) const;

private:
    /**
     * @brief Constructs an engine after factory validation.
     * @param normalizer Converts input rates into counts.
     * @param baselineModel Supplies resident-change estimates.
     * @param stateEstimator Advances each polygon's cumulative state.
     * @param weights Precomputed sensor-to-polygon weights.
     * @param polygons The ordered parking polygons handled by the engine.
     * @param config The time-bin and daily-reset configuration.
     * @param flowStore Injected storage for last-good observations.
     * @param policy The carry-forward and variance-inflation policy.
     */
    EstimationEngine(
        std::shared_ptr<const traffic::RateToCountNormalizer> normalizer,
        std::shared_ptr<const baseline::IBaselineModel> baselineModel,
        std::shared_ptr<const estimation::IStateEstimator> stateEstimator,
        attribution::SensorPolygonWeights weights,
        std::vector<parkere::parking::ParkingPolygon> polygons,
        EngineConfig config,
        std::shared_ptr<ILastGoodFlowStore> flowStore,
        ImputationPolicy policy);

    std::shared_ptr<const traffic::RateToCountNormalizer> normalizer_;
    std::shared_ptr<const baseline::IBaselineModel> baselineModel_;
    std::shared_ptr<const estimation::IStateEstimator> stateEstimator_;
    attribution::SensorPolygonWeights weights_;
    std::vector<parkere::parking::ParkingPolygon> polygons_;
    EngineConfig config_;
    std::shared_ptr<ILastGoodFlowStore> flowStore_;
    ImputationPolicy policy_;
};

}  // namespace parkere::math::engine
