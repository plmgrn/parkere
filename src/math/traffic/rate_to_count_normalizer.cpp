/**
 * @file rate_to_count_normalizer.cpp
 * @brief Implements fixed-bin rate-to-count conversion.
 */

#include "traffic/rate_to_count_normalizer.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <ratio>
#include <string>

namespace parkere::math::traffic {

    namespace {

        /**
         * @brief Represents elapsed time as floating-point hours.
         * @note This allows second-based bin lengths to scale hourly rates.
         */
        using Hours = std::chrono::duration<double, std::ratio<3600>>;

        /**
         * @brief Builds an error that identifies the offending input element.
         * @param index Position of the observation in the input span.
         * @param reason Description of the violated rule.
         * @return An invalid-argument error for the observation.
         */
        common::Error invalidObservation(std::size_t index, const char* reason) {
            return common::Error{
                common::Error::Code::InvalidArgument,
                "raw flow observation #" + std::to_string(index) + ": " + reason};
        }

        /**
         * @brief Reports whether two bins describe the same interval.
         * @param a The first bin.
         * @param b The second bin.
         * @return True when both start and length match.
         */
        bool sameBin(const timebase::TimeBin& a, const timebase::TimeBin& b) {
            return a.start == b.start && a.length == b.length;
        }

        /**
         * @brief Converts a bin length to floating-point hours.
         * @param bin The time bin.
         * @return The bin length in hours.
         */
        double binLengthHours(const timebase::TimeBin& bin) {
            return std::chrono::duration_cast<Hours>(bin.length).count();
        }

        /**
         * @brief Gets the numeric value of a raw rate.
         * @param obs The raw flow observation.
         * @return The rate in vehicles per hour.
         */
        double rateOf(const RawFlowObservation& obs) {
            return obs.rate.value(); //unwrap the strong type to a plain vehicles/hour number
        }

        /**
         * @brief Finds the first validation rule an observation breaks.
         * @param obs The raw flow observation to validate.
         * @param bin The requested fixed time bin.
         * @return A violation description, or nullptr when the observation is valid.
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
         * @brief Builds a count distribution from its expected vehicle count.
         * @param meanCount Expected number of vehicles in the bin.
         * @return A Gaussian count estimate.
         * @note The current model assumes Poisson arrivals, so variance equals
         * the mean; whether this fits the source data remains unverified.
         */
        stats::Gaussian countDistribution(double meanCount) {
            stats::Gaussian g;

            g.mean     = meanCount; //expected vehicles in the bin
            g.variance = meanCount; //Poisson assumption: variance equals the mean

            return g;
        }

        /**
         * @brief Converts one validated rate observation to a count.
         * @param obs The validated raw observation.
         * @param bin The fixed time bin.
         * @return A count-based observation for the requested bin.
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

    /**
     * @brief Converts fixed-bin rates to count-based observations.
     * @param observations Raw rates whose bins must match @p bin.
     * @param bin The positive fixed time bin represented by the result.
     * @return Count-based observations or an error for an invalid bin or input.
     */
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