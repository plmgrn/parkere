/**
 * @file rate_to_count_normalizer.hpp
 * @brief Declares fixed-bin rate-to-count conversion.
 */

#pragma once

#include "common/result.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/flow_observation.hpp"
#include "traffic/raw_flow_observation.hpp"

#include <span>
#include <vector>

namespace parkere::math::traffic {

/**
 * @brief Converts fixed-window rates to count-based observations.
 * @note Sliding windows are unsupported because they overlap and would count
 * the same traffic more than once.
 */
class RateToCountNormalizer final {
public:
    /**
     * @brief Converts each rate observation into a count distribution.
     * @param observations Raw rates whose bins must match @p bin.
     * @param bin The positive fixed time bin represented by the result.
     * @return Count-based observations or an error for an invalid bin or input.
     */
    [[nodiscard]] common::Result<std::vector<FlowObservation>> normalize(
        std::span<const RawFlowObservation> observations,
        timebase::TimeBin bin) const;
};

}  // namespace parkere::math::traffic
