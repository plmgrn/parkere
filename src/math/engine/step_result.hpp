#pragma once

/**
 * @file step_result.hpp
 * @brief Declares the state and estimates returned by an engine step.
 */

#include "engine/engine_state.hpp"
#include "estimation/polygon_estimate.hpp"

#include <vector>

namespace parkere::math::engine {

/**
 * @brief Contains the next engine state and estimates produced for one bin.
 */
struct StepResult {
    /** @brief Caller-owned cumulative state to use for the next step. */
    EngineState state;
    /** @brief Estimates in the engine's configured polygon order. */
    std::vector<estimation::PolygonEstimate> estimates;
};

}  // namespace parkere::math::engine
