/**
 * @file step_input_assembler.cpp
 * @brief Implements assembly of inputs for a math estimation step.
 */

#include "backend/app/step_input_assembler.hpp"

#include <utility>

namespace parkere::backend {

/**
 * @brief Creates the engine input without modifying or filtering observations.
 * @param observations Raw observations of the bin.
 * @param bin The time bin being processed.
 * @param dayType Local day type of the bin.
 * @return The assembled engine input.
 */
StepInput StepInputAssembler::assemble(std::vector<RawFlowObservation> observations,
                                       const TimeBin& bin,
                                       DayType dayType) const {
    return {bin, dayType, std::move(observations)};
}

} // namespace parkere::backend
