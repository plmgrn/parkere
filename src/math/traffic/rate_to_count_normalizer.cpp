#include "traffic/rate_to_count_normalizer.hpp"

namespace parkere::math::traffic {

common::Result<std::vector<FlowObservation>> RateToCountNormalizer::normalize(
    std::span<const RawFlowObservation> observations,
    timebase::TimeBin bin) const {
    (void)observations;
    (void)bin;
    // TODO: Validate fixed-window inputs and calculate count = rate * binLengthHours.
    return common::Error{
        common::Error::Code::NotImplemented,
        "not implemented"};
}

}  // namespace parkere::math::traffic
