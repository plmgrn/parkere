#include "traffic/rate_to_count_normalizer.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <ratio>
#include <string>

namespace parkere::math::traffic {

    namespace {

        /** Floating point hours, so a 5 minute bin becomes 0.0833... exactly enough. */
        using Hours = std::chrono::duration<double, std::ratio<3600>>;

        /**
         * Builds a validation error that points at the offending input element.
         *
         * @param index  position of the observation in the input span
         * @param reason short human readable description of the violated rule
         */
        common::Error invalidObservation(std::size_t index, const char* reason) {
            return common::Error{
                common::Error::Code::InvalidArgument,
                "raw flow observation #" + std::to_string(index) + ": " + reason};
        }

        /**
         * Reports whether two bins describe the same interval.
         * TimeBin has no operator==, so the comparison lives here.
         */
        bool sameBin(const timebase::TimeBin& a, const timebase::TimeBin& b) {
            return a.start == b.start && a.length == b.length;
        }

        /** @return the bin length in hours as a floating point number. */
        double binLengthHours(const timebase::TimeBin& bin) {
            return std::chrono::duration_cast<Hours>(bin.length).count();
        }

        /**
         * Single point of access to the raw rate value.
         * Adjust here if RateVehPerHour exposes its number differently.
         */
        double rateOf(const RawFlowObservation& obs) {
            return obs.rate.value(); //unwrap the strong type to a plain vehicles/hour number
        }

        /**
         * Finds the first rule an observation breaks for the given bin.
         * Rules: window must equal the bin (fixed-window input only),
         * rate must be finite and not negative.
         *
         * @return description of the violated rule, or nullptr when valid
         */
        const char* findViolation(const RawFlowObservation& obs,
                                const timebase::TimeBin& bin) {
            //need to reject sliding or mismatched windows, a rate over another window is not this bin's count
            if (!sameBin(obs.bin, bin)) {
                return "measurement window does not match the requested bin";
            }

            const double rate = rateOf(obs);

            //need to reject NaN and infinity before they poison the cumulative estimator
            if (!std::isfinite(rate)) {
                return "rate is not a finite number";
            }

            //a vehicle rate below zero is a sensor or parsing fault, not a real flow
            if (rate < 0.0) {
                return "rate is negative";
            }

            return nullptr;
        }

        /**
         * Models the uncertainty of a counted number of vehicles.
         * Vehicle arrivals are treated as a Poisson process, so variance equals the
         * mean. Kept as its own function so the noise model can be swapped without
         * touching the conversion logic.
         *
         * @param meanCount expected number of vehicles in the bin
         */
        stats::Gaussian countDistribution(double meanCount) {
            stats::Gaussian g;

            g.mean     = meanCount; //expected vehicles in the bin
            g.variance = meanCount; //Poisson assumption: variance equals the mean

            return g;
        }

        /**
         * Converts one validated observation into a count for the bin.
         * count = rate [vehicles/h] * binLength [h]
         */
        FlowObservation toCount(const RawFlowObservation& obs,
                                const timebase::TimeBin& bin) {
            FlowObservation out;

            //identity of the measurement point is carried over unchanged
            out.sensorId  = obs.sensorId;
            out.direction = obs.direction;
            out.bin       = bin;

            //the only real math here: rate per hour scaled by the bin length in hours
            out.vehicles = countDistribution(rateOf(obs) * binLengthHours(bin));

            //quality is not judged here, downstream weighting decides what to do with it
            out.quality = obs.quality;

            return out;
        }

    }  // namespace

    common::Result<std::vector<FlowObservation>> RateToCountNormalizer::normalize(
        std::span<const RawFlowObservation> observations,
        timebase::TimeBin bin) const {
        //need a positive bin length first, otherwise every element would fail for the same reason
        if (bin.length <= std::chrono::seconds::zero()) {
            return common::Error{
                common::Error::Code::InvalidArgument,
                "bin length must be positive"};
        }

        std::vector<FlowObservation> counts;
        counts.reserve(observations.size()); //output size is known, avoid reallocations

        for (std::size_t i = 0; i < observations.size(); ++i) {
            //validate before converting so no invalid value reaches the estimator
            if (const char* violation = findViolation(observations[i], bin)) {
                return invalidObservation(i, violation);
            }

            counts.push_back(toCount(observations[i], bin));
        }

        return counts;
    }

}  // namespace parkere::math::traffic