#pragma once

#include "common/result.hpp"
#include "timebase/time_bin.hpp"
#include "traffic/flow_observation.hpp"
#include "traffic/raw_flow_observation.hpp"

#include <span>
#include <vector>

namespace parkere::math::traffic {

/** Converts raw rates into count-based flow observations. */
class IFlowNormalizer {
public:
    /** Supports polymorphic destruction through the interface. */
    virtual ~IFlowNormalizer() = default;

    /** Prevents copying an interface value. */
    IFlowNormalizer(const IFlowNormalizer&) = delete;
    /** Prevents copy assignment of an interface value. */
    IFlowNormalizer& operator=(const IFlowNormalizer&) = delete;

    /**
     * Normalizes observations for bin and reports invalid or unsupported input.
     * @param observations The raw rates to normalize.
     * @param bin The fixed time bin represented by the result.
     * @return Count-based observations or an error.
     */
    [[nodiscard]] virtual common::Result<std::vector<FlowObservation>> normalize(
        std::span<const RawFlowObservation> observations,
        timebase::TimeBin bin) const = 0;

protected:
    /** Creates a normalizer interface. */
    IFlowNormalizer() = default;
};

}  // namespace parkere::math::traffic
