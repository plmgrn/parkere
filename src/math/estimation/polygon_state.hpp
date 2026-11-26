/**
 * @file polygon_state.hpp
 * @brief Declares the cumulative state of one parking polygon.
 */

#pragma once

#include "stats/gaussian.hpp"

#include <string>

namespace parkere::math::estimation {

/**
 * @brief Stores cumulative net vehicle change for one polygon.
 */
struct PolygonState {
    /** @brief Identifier of the parking polygon. */
    std::string polygonId;
    /** @brief Cumulative net vehicle change represented as a Gaussian. */
    stats::Gaussian cumulativeNet;
};

}  // namespace parkere::math::estimation
