#pragma once

#include "estimation/polygon_state.hpp"
#include "domain/parking/parking_polygon.hpp"

#include <vector>

namespace parkere::math::engine {

/** Holds caller-owned polygon states for a pure engine step. */
struct EngineState {
    std::vector<estimation::PolygonState> polygonStates;

    /**
     * Creates zero cumulative state entries in polygon-list order.
     * @param polygons The polygons to initialize.
     * @return An engine state with one zero entry per polygon.
     */
    [[nodiscard]] static EngineState zeroFor(
        const std::vector<parkere::parking::ParkingPolygon>& polygons);
};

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
