#pragma once

/**
 * @file step_input_assembler.hpp
 * @brief Declares assembly of inputs for a math estimation step.
 */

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
     * @brief Builds the math library's input for one estimation step.
     * @param observations raw observations of the bin (may be empty if the fetch failed)
     * @param bin the bin being processed
     * @param dayType local day type of the bin
     * @return The assembled engine input.
     */
    [[nodiscard]] StepInput assemble(std::vector<RawFlowObservation> observations,
                                     const TimeBin& bin,
                                     DayType dayType) const;
};

} // namespace parkere::backend
