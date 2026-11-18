#pragma once

#include "estimation/i_state_estimator.hpp"

namespace parkere::math::estimation {

/** Accumulates net flow as cumulativeNet + arrivals - departures. */
class AccumulatingEstimator final : public IStateEstimator {
public:
    /**
     * Advances state by adding arrivals and subtracting departures.
     * @param state The previous polygon state.
     * @param arrivals The estimated arrivals for the bin.
     * @param departures The estimated departures for the bin.
     * @return The updated polygon state.
     */
    [[nodiscard]] PolygonState advance(
        const PolygonState& state,
        const stats::Gaussian& arrivals,
        const stats::Gaussian& departures) const override;
};

}  // namespace parkere::math::estimation
