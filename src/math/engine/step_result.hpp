#pragma once

#include "engine/engine_state.hpp"
#include "estimation/polygon_estimate.hpp"

#include <vector>

namespace parkere::math::engine {

/** Returns the next engine state and the estimates produced for one bin. */
struct StepResult {
    EngineState state;
    std::vector<estimation::PolygonEstimate> estimates;
};

}  // namespace parkere::math::engine
