/**
 * @file accumulating_estimator.cpp
 * @brief Implements cumulative net-flow state updates.
 */

#include "estimation/accumulating_estimator.hpp"

namespace parkere::math::estimation {

/**
 * @brief Adds arrivals and subtracts departures from cumulative state.
 * @param state The previous polygon state.
 * @param arrivals The estimated arrivals for the bin.
 * @param departures The estimated departures for the bin.
 * @return The next polygon state with the updated cumulative net flow.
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
