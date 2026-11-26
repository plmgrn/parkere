#pragma once

/**
 * @file step_input_assembler.hpp
 * @brief Declares assembly of inputs for a math estimation step.
 */

#include <vector>

#include "backend/common/time_types.hpp"
#include "backend/common/traffic_types.hpp"
#include "math/engine/step_input.hpp"

namespace parkere::backend {

using ::parkere::math::engine::StepInput;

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
