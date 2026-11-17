#pragma once

#include <vector>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Provides raw traffic flow observations for one time bin.
 *
 * Returns RAW rates with quality flags. Rate to count conversion is the
 * math library's job (IFlowNormalizer), not the source's.
 */
class IFlowSource {
public:
    virtual ~IFlowSource() = default;

    /**
     * @param bin the time bin to fetch observations for
     * @return observations of every sensor-direction that reported for the bin.
     *         Missing sensors are simply absent, the engine detects and imputes them.
     */
    virtual Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) = 0;
};

} // namespace parkere::backend
