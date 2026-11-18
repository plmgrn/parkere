#pragma once

#include <vector>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Builds the math library's StepInput from fetched data.
 *
 * Pure function object, no I/O, so it is trivial to test.
 */
class StepInputAssembler {
public:
    /**
     * @param observations raw observations of the bin (may be empty if the fetch failed)
     * @param bin the bin being processed
     * @param dayType local day type of the bin
     */
    StepInput assemble(std::vector<RawFlowObservation> observations,
                       const TimeBin& bin,
                       DayType dayType) const;
};

} // namespace parkere::backend
