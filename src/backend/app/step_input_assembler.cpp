#include "backend/app/step_input_assembler.hpp"

#include <utility>

namespace parkere::backend {

/** Creates the engine input without modifying or filtering the raw observations. */
StepInput StepInputAssembler::assemble(std::vector<RawFlowObservation> observations,
                                       const TimeBin& bin,
                                       DayType dayType) const {
    return {bin, dayType, std::move(observations)};
}

} // namespace parkere::backend
