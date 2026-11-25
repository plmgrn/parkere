#include "engine/estimation_engine.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <span>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace parkere::math::engine {
namespace {

using FlowKey = ILastGoodFlowStore::FlowKey;

enum class FlowClass {
    Good,
    Profile,
    Faulty,
    Missing
};

struct ClassifiedFlow {
    FlowKey key;
    FlowClass classification;
    std::optional<traffic::FlowObservation> observation;
};

struct PolygonFlows {
    stats::Gaussian arrivals{0.0, 0.0};
    stats::Gaussian departures{0.0, 0.0};
    std::size_t sensorsUsed = 0;
};

/**
 * Reports whether a fixed interval includes a daily reset instant.
 * @param bin Current time bin.
 * @param resetTime Daily reset time.
 * @return True when the reset falls inside the bin.
 */
bool crossesReset(timebase::TimeBin bin, std::chrono::seconds resetTime) {
    using namespace std::chrono;
    const auto end = bin.end();
    auto reset = floor<days>(bin.start) + resetTime;
    if (reset < bin.start) {
        reset += days{1};
    }

    return reset < end;
}

/**
 * Finds the first normalized observation for a sensor direction.
 * @param key Sensor identifier and direction.
 * @param observations Normalized count observations.
 * @return The matching observation, or no value when absent.
 */
std::optional<traffic::FlowObservation> findObservation(
    const FlowKey& key,
    const std::vector<traffic::FlowObservation>& observations) {
    const auto found = std::find_if(
        observations.begin(),
        observations.end(),
        [&key](const traffic::FlowObservation& observation) {
            return observation.sensorId == key.first
                && observation.direction == key.second;
        });
    if (found == observations.end()) {
        return std::nullopt;
    }

    return *found;
}

/**
 * Classifies an expected flow and attaches its normalized usable observation.
 * @param expectedFlow Sensor identifier and direction.
 * @param rawObservations Current raw observations.
 * @param normalizedObservations Successfully normalized observations and profiles.
 * @return The flow classification and its observation when usable.
 */
common::Result<ClassifiedFlow> classify(
    const FlowKey& expectedFlow,
    const std::span<const traffic::RawFlowObservation> rawObservations,
    const std::vector<traffic::FlowObservation>& normalizedObservations) {
    const auto raw = std::find_if(
        rawObservations.begin(),
        rawObservations.end(),
        [&expectedFlow](const traffic::RawFlowObservation& observation) {
            return observation.sensorId == expectedFlow.first
                && observation.direction == expectedFlow.second;
        });
    if (raw == rawObservations.end()) {
        return ClassifiedFlow{expectedFlow, FlowClass::Missing, std::nullopt};
    }

    if (raw->quality != traffic::DataQuality::Ok
        && raw->quality != traffic::DataQuality::Profile) {
        return ClassifiedFlow{expectedFlow, FlowClass::Faulty, std::nullopt};
    }

    const auto normalized = findObservation(expectedFlow, normalizedObservations);
    if (!normalized || normalized->quality != raw->quality) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "normalizer did not return the expected observation with its quality"};
    }

    const FlowClass classification = raw->quality == traffic::DataQuality::Ok
        ? FlowClass::Good : FlowClass::Profile;
    return ClassifiedFlow{expectedFlow, classification, normalized};
}

/**
 * Resolves a good, faulty, or missing flow into its current-bin observation.
 * @param flow Classified expected flow.
 * @param store Injected last-good observation store.
 * @param policy Carry-forward policy.
 * @param now Current bin start.
 * @param binLength Current fixed bin length.
 * @return Current good or carried observation, or no value when dropped.
 */
common::Result<std::optional<traffic::FlowObservation>> resolveFlow(
    const ClassifiedFlow& flow,
    const ILastGoodFlowStore& store,
    const ImputationPolicy& policy,
    std::chrono::sys_seconds now,
    std::chrono::seconds binLength) {
    if (flow.classification == FlowClass::Good || flow.classification == FlowClass::Profile) {
        return flow.observation;
    }

    const auto lastGood = store.lastGood(flow.key);
    if (!lastGood || binLength <= std::chrono::seconds::zero()) {
        return std::optional<traffic::FlowObservation>{};
    }

    const auto elapsed = now - lastGood->bin.start;
    if (elapsed < std::chrono::seconds::zero()) {
        return std::optional<traffic::FlowObservation>{};
    }

    //need to count a partial cadence as a full bin so a flow is never carried too long
    const auto wholeBins = elapsed / binLength;
    const auto remainder = elapsed % binLength;
    const auto ageBins = wholeBins + (remainder == std::chrono::seconds::zero() ? 0 : 1);
    if (ageBins > policy.maxCarryBins) {
        return std::optional<traffic::FlowObservation>{};
    }

    const double inflatedVariance =
        lastGood->vehicles.variance * policy.varianceInflation;
    if (!std::isfinite(lastGood->vehicles.mean)
        || !std::isfinite(inflatedVariance)
        || inflatedVariance < 0.0) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "carried flow has a non-finite mean or variance"};
    }

    traffic::FlowObservation carried = *lastGood;
    carried.bin = {now, binLength};
    carried.vehicles.variance = inflatedVariance;
    carried.quality = traffic::DataQuality::Imputed;
    return std::optional<traffic::FlowObservation>{carried};
}

/**
 * Computes each polygon's carried-or-dropped and profile shares over expected flow weights.
 * Arrival and departure attribution weights both contribute to each flow's total.
 * @param weights Sensor-to-polygon arrival and departure weights.
 * @param flows Classified expected flows.
 * @param polygonCount Number of ordered polygons in the engine.
 * @return Per-polygon shares, or an error for invalid weight entries.
 */
struct InputShares {
    double imputed{0.0};
    double profile{0.0};
};

common::Result<std::vector<InputShares>> computeInputShares(
    const attribution::SensorPolygonWeights& weights,
    const std::vector<ClassifiedFlow>& flows,
    std::size_t polygonCount) {
    std::vector<double> allWeights(polygonCount, 0.0);
    std::vector<InputShares> shares(polygonCount);

    for (const auto& flow : flows) {
        const auto add = [&](const std::vector<attribution::WeightEntry>& entries)
            -> common::Result<void> {
            for (const auto& entry : entries) {
                if (entry.polygonIndex >= polygonCount
                    || !std::isfinite(entry.weight)
                    || entry.weight < 0.0) {
                    return common::Error{
                        common::Error::Code::InvalidArgument,
                        "sensor weight has an invalid polygon index or value"};
                }

                allWeights[entry.polygonIndex] += entry.weight;
                if (flow.classification == FlowClass::Profile) {
                    shares[entry.polygonIndex].profile += entry.weight;
                } else if (flow.classification != FlowClass::Good) {
                    shares[entry.polygonIndex].imputed += entry.weight;
                }
            }

            return {};
        };

        const auto arrivalResult = add(weights.arrivalsOf(flow.key.first, flow.key.second));
        if (!arrivalResult.ok()) {
            return *arrivalResult.error();
        }
        const auto departureResult = add(weights.departuresOf(flow.key.first, flow.key.second));
        if (!departureResult.ok()) {
            return *departureResult.error();
        }
    }

    //need to define a zero denominator as zero imputed share and keep rounding within [0, 1]
    for (std::size_t polygonIndex = 0; polygonIndex < polygonCount; ++polygonIndex) {
        if (allWeights[polygonIndex] > 0.0) {
            shares[polygonIndex].imputed =
                std::clamp(shares[polygonIndex].imputed / allWeights[polygonIndex], 0.0, 1.0);
            shares[polygonIndex].profile =
                std::clamp(shares[polygonIndex].profile / allWeights[polygonIndex], 0.0, 1.0);
        }
    }

    return shares;
}

/**
 * Aggregates resolved flow counts and sensor usage for one polygon.
 * @param polygonIndex Polygon index being estimated.
 * @param weights Sensor-to-polygon arrival and departure weights.
 * @param flows Expected flows and their resolved observations.
 * @return Weighted arrivals, departures, and contributing flow count.
 */
PolygonFlows aggregatePolygonFlows(
    std::size_t polygonIndex,
    const attribution::SensorPolygonWeights& weights,
    const std::vector<ClassifiedFlow>& flows) {
    std::vector<stats::Gaussian> arrivalValues;
    std::vector<stats::Gaussian> departureValues;
    std::size_t sensorsUsed = 0;

    for (const auto& flow : flows) {
        if (!flow.observation) {
            continue;
        }

        bool contributes = false;
        for (const auto& weight : weights.arrivalsOf(flow.key.first, flow.key.second)) {
            if (weight.polygonIndex == polygonIndex && weight.weight > 0.0) {
                arrivalValues.push_back(flow.observation->vehicles.scale(weight.weight));
                contributes = true;
            }
        }
        for (const auto& weight : weights.departuresOf(flow.key.first, flow.key.second)) {
            if (weight.polygonIndex == polygonIndex && weight.weight > 0.0) {
                departureValues.push_back(flow.observation->vehicles.scale(weight.weight));
                contributes = true;
            }
        }
        if (contributes) {
            ++sensorsUsed;
        }
    }

    return {stats::sum(arrivalValues), stats::sum(departureValues), sensorsUsed};
}

struct PolygonStep {
    estimation::PolygonState state;
    estimation::PolygonEstimate estimate;
};

/**
 * Produces one polygon's next state and output estimate.
 * @param polygon Polygon being estimated.
 * @param inputState Caller-supplied previous state for this polygon.
 * @param bin Current time bin.
 * @param dayType Current profile day type.
 * @param reset Whether the cumulative state resets before this step.
 * @param polygonIndex Polygon index in the ordered input vector.
 * @param weights Sensor-to-polygon arrival and departure weights.
 * @param flows Expected flows and their resolved observations.
 * @param shares Weighted shares of carried, dropped, and profile flows.
 * @param baselineModel Supplies the profile level for this polygon and bin.
 * @param stateEstimator Advances the cumulative state.
 * @return The next polygon state and estimate, or a baseline error.
 */
common::Result<PolygonStep> computePolygonStep(
    const parkere::parking::ParkingPolygon& polygon,
    const estimation::PolygonState& inputState,
    timebase::TimeBin bin,
    timebase::DayType dayType,
    bool reset,
    std::size_t polygonIndex,
    const attribution::SensorPolygonWeights& weights,
    const std::vector<ClassifiedFlow>& flows,
    InputShares shares,
    const baseline::IBaselineModel& baselineModel,
    const estimation::IStateEstimator& stateEstimator) {
    const PolygonFlows polygonFlows =
        aggregatePolygonFlows(polygonIndex, weights, flows);
    estimation::PolygonState startingState = inputState;
    if (reset) {
        startingState.cumulativeNet = {0.0, 0.0};
    }

    const estimation::PolygonState nextState =
        stateEstimator.advance(startingState, polygonFlows.arrivals, polygonFlows.departures);
    const auto baselineResult = baselineModel.residentChange(polygon, bin, dayType);
    if (!baselineResult.ok()) {
        return *baselineResult.error();
    }

    const stats::Gaussian parkedDemand =
        nextState.cumulativeNet.subtract(*baselineResult.value());
    const stats::Gaussian freeSpaces =
        stats::Gaussian{
            polygon.capacity.value_or(std::numeric_limits<double>::quiet_NaN()), 0.0}
            .subtract(parkedDemand);

    return PolygonStep{
        nextState,
        {
            polygon.id,
            bin,
            polygonFlows.arrivals,
            polygonFlows.departures,
            nextState.cumulativeNet,
            parkedDemand,
            freeSpaces,
            {polygonFlows.sensorsUsed, shares.imputed, "configured weights", shares.profile}}};
}

/**
 * Reports whether the imputation policy has valid bounds.
 * @param policy Candidate policy.
 * @return True when carry age is nonnegative and variance inflation is finite and at least 1.
 */
bool validPolicy(const ImputationPolicy& policy) {
    return policy.maxCarryBins >= 0
        && std::isfinite(policy.varianceInflation)
        && policy.varianceInflation >= 1.0;
}

}  // namespace

/**
 * Creates an engine from strategies and its injected last-good flow store.
 * @param normalizer Converts input rates into counts.
 * @param baselineModel Supplies resident-change estimates.
 * @param stateEstimator Advances each polygon's cumulative state.
 * @param weights Precomputed sensor-to-polygon weights.
 * @param polygons The ordered parking polygons handled by the engine.
 * @param config The time-bin and daily-reset configuration.
 * @param flowStore Injected storage for last-good observations.
 * @param policy The carry-forward and variance-inflation policy.
 * @return A configured engine or InvalidArgument for an invalid policy or store.
 */
common::Result<EstimationEngine> EstimationEngine::create(
    std::shared_ptr<const traffic::IFlowNormalizer> normalizer,
    std::shared_ptr<const baseline::IBaselineModel> baselineModel,
    std::shared_ptr<const estimation::IStateEstimator> stateEstimator,
    attribution::SensorPolygonWeights weights,
    std::vector<parkere::parking::ParkingPolygon> polygons,
    EngineConfig config,
    std::shared_ptr<ILastGoodFlowStore> flowStore,
    ImputationPolicy policy) {
    if (!validPolicy(policy)) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "imputation policy requires maxCarryBins >= 0 and finite varianceInflation >= 1"};
    }
    if (!flowStore) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "last-good flow store must not be null"};
    }

    return EstimationEngine{
        std::move(normalizer),
        std::move(baselineModel),
        std::move(stateEstimator),
        std::move(weights),
        std::move(polygons),
        config,
        std::move(flowStore),
        policy};
}

/**
 * Creates an engine after its policy and store have been validated.
 * @param normalizer Converts input rates into counts.
 * @param baselineModel Supplies resident-change estimates.
 * @param stateEstimator Advances each polygon's cumulative state.
 * @param weights Precomputed sensor-to-polygon weights.
 * @param polygons The ordered parking polygons handled by the engine.
 * @param config The time-bin and daily-reset configuration.
 * @param flowStore Injected storage for last-good observations.
 * @param policy The carry-forward and variance-inflation policy.
 */
EstimationEngine::EstimationEngine(
    std::shared_ptr<const traffic::IFlowNormalizer> normalizer,
    std::shared_ptr<const baseline::IBaselineModel> baselineModel,
    std::shared_ptr<const estimation::IStateEstimator> stateEstimator,
    attribution::SensorPolygonWeights weights,
    std::vector<parkere::parking::ParkingPolygon> polygons,
    EngineConfig config,
    std::shared_ptr<ILastGoodFlowStore> flowStore,
    ImputationPolicy policy)
    : normalizer_(std::move(normalizer)),
      baselineModel_(std::move(baselineModel)),
      stateEstimator_(std::move(stateEstimator)),
      weights_(std::move(weights)),
      polygons_(std::move(polygons)),
      config_(config),
      flowStore_(std::move(flowStore)),
      policy_(policy) {}

/**
 * Runs one estimation step with quality filtering and last-good carry-forward.
 * @param input The measurements and time classification for this step.
 * @param state The caller-supplied previous state.
 * @return The next state and polygon estimates, or an error.
 */
common::Result<StepResult> EstimationEngine::step(
    const StepInput& input,
    const EngineState& state) const {
    if (!normalizer_ || !baselineModel_ || !stateEstimator_ || !flowStore_) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "engine strategies and last-good flow store must not be null"};
    }
    if (input.bin.length <= std::chrono::seconds::zero()
        || input.bin.length != config_.binLength
        || config_.binLength <= std::chrono::seconds::zero()
        || config_.dailyResetTime < std::chrono::seconds::zero()
        || config_.dailyResetTime >= std::chrono::days{1}) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "bin lengths and daily reset time are invalid"};
    }
    if (state.polygonStates.size() != polygons_.size()) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "state polygon count does not match engine polygons"};
    }

    const auto expectedFlows = weights_.expectedFlows();
    const std::set<FlowKey> expectedSet(expectedFlows.begin(), expectedFlows.end());
    std::set<FlowKey> seenFlows;
    std::vector<traffic::RawFlowObservation> usableInputs;
    usableInputs.reserve(input.flows.size());

    //Profiles contribute to this step but are not recorded as fresh observations.
    for (const auto& flow : input.flows) {
        const FlowKey key{flow.sensorId, flow.direction};
        if (expectedSet.contains(key)) {
            if (!seenFlows.insert(key).second) {
                return common::Error{
                    common::Error::Code::InvalidArgument,
                    "multiple observations were provided for one expected flow"};
            }
            if (flow.quality == traffic::DataQuality::Ok
                || flow.quality == traffic::DataQuality::Profile) {
                usableInputs.push_back(flow);
            }
        }
    }

    const auto normalizedResult = normalizer_->normalize(usableInputs, input.bin);
    if (!normalizedResult.ok()) {
        return *normalizedResult.error();
    }

    std::vector<ClassifiedFlow> flows;
    flows.reserve(expectedFlows.size());
    for (const auto& key : expectedFlows) {
        auto classified = classify(key, input.flows, *normalizedResult.value());
        if (!classified.ok()) {
            return *classified.error();
        }
        flows.push_back(*classified.value());
    }

    //Resolve every expected flow before polygon aggregation so missing and faulty inputs share policy.
    for (auto& flow : flows) {
        auto resolved = resolveFlow(
            flow, *flowStore_, policy_, input.bin.start, input.bin.length);
        if (!resolved.ok()) {
            return *resolved.error();
        }
        flow.observation = *resolved.value();
    }

    const auto sharesResult = computeInputShares(weights_, flows, polygons_.size());
    if (!sharesResult.ok()) {
        return *sharesResult.error();
    }

    StepResult result{EngineState{}, {}};
    result.state.polygonStates.reserve(polygons_.size());
    result.estimates.reserve(polygons_.size());
    const bool reset = crossesReset(input.bin, config_.dailyResetTime);

    for (std::size_t polygonIndex = 0; polygonIndex < polygons_.size(); ++polygonIndex) {
        const auto& polygon = polygons_[polygonIndex];
        const auto& inputState = state.polygonStates[polygonIndex];
        if (inputState.polygonId != polygon.id) {
            return common::Error{
                common::Error::Code::InvalidArgument,
                "state polygon order does not match engine polygons"};
        }

        const auto polygonStep = computePolygonStep(
            polygon,
            inputState,
            input.bin,
            input.dayType,
            reset,
            polygonIndex,
            weights_,
            flows,
            (*sharesResult.value())[polygonIndex],
            *baselineModel_,
            *stateEstimator_);
        if (!polygonStep.ok()) {
            return *polygonStep.error();
        }

        result.state.polygonStates.push_back(polygonStep.value()->state);
        result.estimates.push_back(polygonStep.value()->estimate);
    }

    //Only persist current good values after the whole step succeeds.
    for (const auto& flow : flows) {
        if (flow.classification == FlowClass::Good && flow.observation) {
            flowStore_->recordGood(*flow.observation);
        }
    }

    return result;
}

}  // namespace parkere::math::engine
