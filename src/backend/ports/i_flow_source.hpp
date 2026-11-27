#pragma once

/**
 * @file i_flow_source.hpp
 * @brief Declares the backend traffic-flow source interface.
 */

#include <vector>

#include "backend/common/result.hpp"
#include "backend/common/time_types.hpp"
#include "backend/common/traffic_types.hpp"

namespace parkere::backend {

/**
 * @brief Provides raw traffic flow observations for one time bin.
 *
 * Returns RAW rates with quality flags. Rate to count conversion is the
 * math library's job, not the source's.
 */
class IFlowSource {
public:
    IFlowSource() = default;
    IFlowSource(const IFlowSource&) = default;
    IFlowSource& operator=(const IFlowSource&) = default;
    IFlowSource(IFlowSource&&) = default;
    IFlowSource& operator=(IFlowSource&&) = default;

    /** @brief Destroys the flow-source interface. */
    virtual ~IFlowSource() = default;

    /**
     * @brief Fetches flow observations for one time bin.
     * @param bin the time bin to fetch observations for
     * @return observations of every sensor-direction that reported for the bin.
     *         Missing sensors are simply absent, the engine detects and imputes them.
     * @policy This port exposes raw rates; conversion to counts belongs to math traffic.
     * @owner RawFlowObservation is defined in domain/traffic/raw_flow_observation.hpp.
     */
    virtual Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) = 0;
};

} // namespace parkere::backend
