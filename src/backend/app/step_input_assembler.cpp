/**
 * @file step_input_assembler.cpp
 * @brief Implements assembly of inputs for a math estimation step.
 */

#include "app/step_input_assembler.hpp"

#include <utility>

namespace parkere::backend {

/**
 * @brief Creates the engine input without modifying or filtering observations.
 */
StepInput StepInputAssembler::assemble(std::vector<RawFlowObservation> observations,
                                       const TimeBin& bin,
                                       DayType dayType) const {
    return {bin, dayType, std::move(observations)};
}

} // namespace parkere::backend
