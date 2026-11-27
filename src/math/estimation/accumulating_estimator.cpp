/**
 * @file accumulating_estimator.cpp
 * @brief Implements cumulative net-flow state updates.
 */

#include "estimation/accumulating_estimator.hpp"

namespace parkere::math::estimation {

/**
 * @brief Adds arrivals and subtracts departures from cumulative state.
 * @policy Uses the independence assumption defined by Gaussian::add and Gaussian::subtract.
 */
PolygonState AccumulatingEstimator::advance(
    const PolygonState& state,
    const stats::Gaussian& arrivals,
    const stats::Gaussian& departures) const {
    return {
        state.polygonId,
        state.cumulativeNet.add(arrivals).subtract(departures)};
}

}  // namespace parkere::math::estimation
