#pragma once

#include "traffic/i_flow_normalizer.hpp"

namespace parkere::math::traffic {

/**
 * Converts fixed-window rates to counts using count = rate * binLengthHours.
 * Only fixed-window data may be supplied because sliding windows overlap and
 * would count the same traffic more than once.
 */
class RateToCountNormalizer final : public IFlowNormalizer {
public:
    /**
     * Converts each supported rate observation to a count-based observation.
     * @param observations The raw rates to normalize.
     * @param bin The fixed time bin represented by the result.
     * @return Count-based observations or an error.
     */
    [[nodiscard]] common::Result<std::vector<FlowObservation>> normalize(
        std::span<const RawFlowObservation> observations,
        timebase::TimeBin bin) const override;
};

}  // namespace parkere::math::traffic
