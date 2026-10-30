#include "engine/estimation_engine.hpp"

#include <set>
#include <utility>

namespace parkere::math::engine {
namespace {

/** Reports whether a fixed interval includes a daily reset instant. */
bool crossesReset(
    timebase::TimeBin bin,
    std::chrono::seconds resetTime) {
    using namespace std::chrono;
    const auto end = bin.end();
    auto reset = floor<days>(bin.start) + resetTime;
    if (reset < bin.start) {
        reset += days{1};
    }
    return reset < end;
}

}  // namespace

EstimationEngine::EstimationEngine(
    std::shared_ptr<const traffic::IFlowNormalizer> normalizer,
    std::shared_ptr<const baseline::IBaselineModel> baselineModel,
    std::shared_ptr<const estimation::IStateEstimator> stateEstimator,
    attribution::SensorPolygonWeights weights,
    std::vector<parkere::parking::ParkingPolygon> polygons,
    EngineConfig config)
    : normalizer_(std::move(normalizer)),
      baselineModel_(std::move(baselineModel)),
      stateEstimator_(std::move(stateEstimator)),
      weights_(std::move(weights)),
      polygons_(std::move(polygons)),
      config_(config) {}

common::Result<StepResult> EstimationEngine::step(
    const StepInput& input,
    const EngineState& state) const {
    if (!normalizer_ || !baselineModel_ || !stateEstimator_) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "engine strategies must not be null"};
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

    // Normalize raw rates once so every polygon uses the same fixed-bin counts.
    const auto normalizedResult = normalizer_->normalize(input.flows, input.bin);
    if (!normalizedResult.ok()) {
        return *normalizedResult.error();
    }

    const auto& flows = *normalizedResult.value();
    StepResult result{EngineState{}, {}};
    result.state.polygonStates.reserve(polygons_.size());
    result.estimates.reserve(polygons_.size());
    const bool reset = crossesReset(input.bin, config_.dailyResetTime);

    // Aggregate each directed sensor's count using its polygon attribution weights.
    for (std::size_t polygonIndex = 0; polygonIndex < polygons_.size(); ++polygonIndex) {
        const auto& polygon = polygons_[polygonIndex];
        const auto& inputState = state.polygonStates[polygonIndex];
        if (inputState.polygonId != polygon.id) {
            return common::Error{
                common::Error::Code::InvalidArgument,
                "state polygon order does not match engine polygons"};
        }

        std::vector<stats::Gaussian> arrivalValues;
        std::vector<stats::Gaussian> departureValues;
        std::set<std::pair<std::string, int>> usedSensors;
        std::size_t contributingObservations = 0;
        std::size_t imputedObservations = 0;

        for (const auto& flow : flows) {
            bool contributes = false;
            for (const auto& weight : weights_.arrivalsOf(flow.sensorId, flow.direction)) {
                if (weight.polygonIndex >= polygons_.size()) {
                    return common::Error{
                        common::Error::Code::InvalidArgument,
                        "arrival weight refers to an unknown polygon"};
                }
                if (weight.polygonIndex == polygonIndex) {
                    arrivalValues.push_back(flow.vehicles.scale(weight.weight));
                    contributes = true;
                }
            }
            for (const auto& weight : weights_.departuresOf(flow.sensorId, flow.direction)) {
                if (weight.polygonIndex >= polygons_.size()) {
                    return common::Error{
                        common::Error::Code::InvalidArgument,
                        "departure weight refers to an unknown polygon"};
                }
                if (weight.polygonIndex == polygonIndex) {
                    departureValues.push_back(flow.vehicles.scale(weight.weight));
                    contributes = true;
                }
            }
            if (contributes) {
                usedSensors.emplace(flow.sensorId, flow.direction);
                ++contributingObservations;
                if (flow.quality == traffic::DataQuality::Imputed) {
                    ++imputedObservations;
                }
            }
        }

        const stats::Gaussian arrivals = stats::sum(arrivalValues);
        const stats::Gaussian departures = stats::sum(departureValues);
        estimation::PolygonState startingState = inputState;
        if (reset) {
            startingState.cumulativeNet = {0.0, 0.0};
        }

        // Apply the injected estimator and baseline model to produce one polygon estimate.
        const estimation::PolygonState nextState =
            stateEstimator_->advance(startingState, arrivals, departures);
        const auto baselineResult =
            baselineModel_->residentChange(polygon, input.bin, input.dayType);
        if (!baselineResult.ok()) {
            return *baselineResult.error();
        }
        const stats::Gaussian parkedDemand =
            nextState.cumulativeNet.subtract(*baselineResult.value());
        const stats::Gaussian freeSpaces =
            stats::Gaussian{polygon.capacity, 0.0}.subtract(parkedDemand);
        const double imputedShare = contributingObservations == 0
            ? 0.0
            : static_cast<double>(imputedObservations)
                / static_cast<double>(contributingObservations);

        result.state.polygonStates.push_back(nextState);
        result.estimates.push_back({
            polygon.id,
            input.bin,
            arrivals,
            departures,
            nextState.cumulativeNet,
            parkedDemand,
            freeSpaces,
            {usedSensors.size(), imputedShare, "configured weights"}});
    }

    // TODO: Confirm quality filtering and whether imputedShare is observation- or vehicle-weighted.
    return result;
}

}  // namespace parkere::math::engine
