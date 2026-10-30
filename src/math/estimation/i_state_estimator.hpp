#pragma once

#include "estimation/polygon_state.hpp"
#include "stats/gaussian.hpp"

namespace parkere::math::estimation {

/** Advances cumulative state from estimated arrivals and departures. */
class IStateEstimator {
public:
    /** Supports polymorphic destruction through the interface. */
    virtual ~IStateEstimator() = default;

    /** Prevents copying an interface value. */
    IStateEstimator(const IStateEstimator&) = delete;
    /** Prevents copy assignment of an interface value. */
    IStateEstimator& operator=(const IStateEstimator&) = delete;

    /**
     * Returns the next polygon state after applying this bin's flows.
     * @param state The previous polygon state.
     * @param arrivals The estimated arrivals for the bin.
     * @param departures The estimated departures for the bin.
     * @return The updated polygon state.
     */
    [[nodiscard]] virtual PolygonState advance(
        const PolygonState& state,
        const stats::Gaussian& arrivals,
        const stats::Gaussian& departures) const = 0;

protected:
    /** Creates a state-estimator interface. */
    IStateEstimator() = default;
};

}  // namespace parkere::math::estimation
