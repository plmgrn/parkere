#include "estimation/accumulating_estimator.hpp"

namespace parkere::math::estimation {

PolygonState AccumulatingEstimator::advance(
    const PolygonState& state,
    const stats::Gaussian& arrivals,
    const stats::Gaussian& departures) const {
    return {
        state.polygonId,
        state.cumulativeNet.add(arrivals).subtract(departures)};
}

}  // namespace parkere::math::estimation
