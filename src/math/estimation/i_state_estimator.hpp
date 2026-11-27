/**
 * @file i_state_estimator.hpp
 * @brief Declares the interface for advancing polygon cumulative state.
 */

#pragma once

#include "estimation/polygon_state.hpp"
#include "stats/gaussian.hpp"

namespace parkere::math::estimation {

/**
 * @brief Advances cumulative state from estimated arrivals and departures.
 */
class IStateEstimator {
public:
    /** @brief Supports polymorphic destruction through the interface. */
    virtual ~IStateEstimator() = default;

    /** @brief Prevents copying an interface value. */
    IStateEstimator(const IStateEstimator&) = delete;
    /** @brief Prevents copy assignment of an interface value. */
    IStateEstimator& operator=(const IStateEstimator&) = delete;
    IStateEstimator(IStateEstimator&&) = delete;
    IStateEstimator& operator=(IStateEstimator&&) = delete;

    /**
     * @brief Applies one bin's flows to the previous polygon state.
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
    /** @brief Creates a state-estimator interface. */
    IStateEstimator() = default;
};

}  // namespace parkere::math::estimation
