#pragma once

/**
 * @file engine_state.hpp
 * @brief Declares caller-owned cumulative state for the estimation engine.
 */

#include "estimation/polygon_state.hpp"
#include "domain/parking/parking_polygon.hpp"

#include <vector>

namespace parkere::math::engine {

/**
 * @brief Holds caller-owned polygon states for an engine step.
 */
struct EngineState {
    /** @brief Polygon states in the engine's configured polygon order. */
    std::vector<estimation::PolygonState> polygonStates;

    /**
     * @brief Creates zero cumulative state entries in polygon-list order.
     * @param polygons The polygons to initialize.
     * @return An engine state with one zero entry per polygon.
     */
    [[nodiscard]] static EngineState zeroFor(
        const std::vector<parkere::parking::ParkingPolygon>& polygons);
};

/**
 * @brief Creates zero cumulative state entries in polygon-list order.
 * @param polygons The polygons to initialize.
 * @return An engine state with one zero entry per polygon.
 */
inline EngineState EngineState::zeroFor(
    const std::vector<parkere::parking::ParkingPolygon>& polygons) {
    EngineState state;
    state.polygonStates.reserve(polygons.size());
    for (const auto& polygon : polygons) {
        state.polygonStates.push_back({polygon.id, {0.0, 0.0}});
    }
    return state;
}

}  // namespace parkere::math::engine
