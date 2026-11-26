#include "backend/app/occupancy_estimation_service.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>

namespace parkere::backend {

OccupancyEstimationService::OccupancyEstimationService(EstimationPorts ports,
                                                       WeightsProvider weights,
                                                       StepInputAssembler assembler,
                                                       EstimateProjector projector,
                                                       IEstimateHistoryStore& history,
                                                       EngineConfig engineConfig)
    : ports_(ports),
      weights_(std::move(weights)),
      assembler_(std::move(assembler)),
      projector_(std::move(projector)),
      history_(history),
      engineConfig_(std::move(engineConfig)) {}

OccupancyEstimationService::~OccupancyEstimationService() = default;

/** Loads parking topology before optional traffic topology and builds the estimator. */
Status OccupancyEstimationService::initialize() {
    const auto fail = [this](const Error& error) {
        status_.lastError = error.message;
        ++status_.consecutiveFailures;
        return Status{error};
    };

    const Result<std::vector<ParkingAreaData>> areaResult = ports_.polygons.fetchAreas();
    if (!areaResult.ok())
        return fail(*areaResult.error());
    areas_ = *areaResult.value();
    polygons_.clear();
    polygons_.reserve(areas_.size());
    for (const ParkingAreaData& area : areas_)
        polygons_.push_back(area.polygon);

    const Result<std::vector<DirectedSensor>> sensorResult = ports_.sensors.fetchSensors();
    if (!sensorResult.ok())
        return fail(*sensorResult.error());

    const Result<SensorPolygonWeights> weightsResult =
        weights_.weightsFor(*sensorResult.value(), polygons_);
    if (!weightsResult.ok())
        return fail(*weightsResult.error());

    if (engineConfig_.binLength <= std::chrono::seconds::zero())
        return fail(Error{Error::Code::InvalidArgument, "Engine bin length must be positive"});

    // No baseline dataset is wired yet; an empty table uses the model's zero-change fallback.
    const BaselineTable baselineTable{std::vector<ResidentChange>{}};
    const auto baselineResult = ProfileBaselineModel::create(
        baselineTable,
        std::chrono::hours{1},
        engineConfig_.binLength,
        BaselineInterpolation::Step);
    if (!baselineResult.ok())
        return fail(*baselineResult.error());

    const auto engineResult = EstimationEngine::create(
        std::make_shared<RateToCountNormalizer>(),
        *baselineResult.value(),
        std::make_shared<AccumulatingEstimator>(),
        *weightsResult.value(),
        polygons_,
        engineConfig_,
        std::make_shared<InMemoryLastGoodFlowStore>());
    if (!engineResult.ok())
        return fail(*engineResult.error());

    auto nextEngine = std::make_unique<EstimationEngine>(*engineResult.value());
    EngineState nextState = EngineState::zeroFor(polygons_);
    sensors_ = *sensorResult.value();
    engine_ = std::move(nextEngine);
    state_ = std::move(nextState);
    status_ = {};
    return {};
}

/** Processes the latest complete bin, using empty flows when the live fetch fails. */
Status OccupancyEstimationService::onTick() {
    const auto fail = [this](const Error& error) {
        status_.lastError = error.message;
        ++status_.consecutiveFailures;
        return Status{error};
    };
    if (!engine_ || !state_)
        return fail(Error{Error::Code::InvalidArgument, "Estimation service is not initialized"});
    if (engineConfig_.binLength <= std::chrono::seconds::zero())
        return fail(Error{Error::Code::InvalidArgument, "Engine bin length must be positive"});

    const TimeBin bin = latestCompleteBin(ports_.clock.now());
    if (status_.lastProcessedBin && bin.start <= status_.lastProcessedBin->start)
        return {};

    std::vector<RawFlowObservation> observations;
    std::optional<Error> flowError;
    const Result<std::vector<RawFlowObservation>> flowResult = ports_.flows.fetchBin(bin);
    if (flowResult.ok()) {
        observations = *flowResult.value();
    } else {
        flowError = *flowResult.error();
    }

    const Result<DayType> dayTypeResult = ports_.dayContext.dayTypeFor(bin);
    if (!dayTypeResult.ok())
        return fail(*dayTypeResult.error());

    std::vector<SensorTraffic> traffic;
    traffic.reserve(observations.size());
    for (const RawFlowObservation& observation : observations) {
        if (observation.quality == parkere::math::traffic::DataQuality::Ok) {
            traffic.push_back({
                observation.sensorId,
                observation.direction,
                observation.rate.value()});
        }
    }

    const StepInput input = assembler_.assemble(
        std::move(observations), bin, *dayTypeResult.value());
    const Result<StepResult> result = engine_->step(input, *state_);
    if (!result.ok())
        return fail(*result.error());

    BinSnapshot snapshot = projector_.project(result.value()->estimates, polygons_);
    std::size_t areasUsingFreshTraffic = 0;
    for (const auto& estimate : result.value()->estimates) {
        // A non-imputed share with a contributing sensor means a current good flow reached this area.
        if (estimate.provenance.sensorsUsed > 0 && estimate.provenance.imputedShare < 1.0)
            ++areasUsingFreshTraffic;
    }

    status_.localFreshTrafficReadings = static_cast<std::size_t>(std::count_if(
        traffic.begin(), traffic.end(), [this](const SensorTraffic& reading) {
            return std::any_of(sensors_.begin(), sensors_.end(),
                [&reading](const DirectedSensor& sensor) {
                    return sensor.id == reading.sensorId && sensor.direction == reading.direction;
                });
        }));
    status_.areasUsingFreshTraffic = areasUsingFreshTraffic;
    status_.areasWithScores = static_cast<std::size_t>(std::count_if(
        snapshot.polygons.begin(), snapshot.polygons.end(),
        [](const PolygonOccupancy& polygon) { return polygon.score.has_value(); }));
    status_.totalAreas = snapshot.polygons.size();
    snapshot.bin = bin;
    snapshot.traffic = std::move(traffic);
    history_.append(std::move(snapshot));
    state_ = result.value()->state;
    status_.lastProcessedBin = bin;
    if (flowError) {
        status_.lastError = flowError->message;
        ++status_.consecutiveFailures;
    } else {
        status_.lastError.reset();
        status_.consecutiveFailures = 0;
    }
    return {};
}

/** @return a copy of the current service health information. */
ServiceStatus OccupancyEstimationService::status() const {
    return status_;
}

/** @return the topology loaded by initialize(). */
const std::vector<ParkingPolygon>& OccupancyEstimationService::polygons() const {
    return polygons_;
}

const std::vector<ParkingAreaData>& OccupancyEstimationService::areas() const {
    return areas_;
}

/** @return the directed sensors loaded by initialize(). */
const std::vector<DirectedSensor>& OccupancyEstimationService::sensors() const {
    return sensors_;
}

/** Returns the newest bin whose end is no later than now. */
TimeBin OccupancyEstimationService::latestCompleteBin(TimePoint now) const {
    using namespace std::chrono;

    const seconds binLength = engineConfig_.binLength;
    const seconds elapsed = now.time_since_epoch();
    auto binIndex = elapsed / binLength;
    if (elapsed < seconds::zero() && elapsed % binLength != seconds::zero())
        --binIndex;
    const sys_seconds currentBinStart{binIndex * binLength};
    return {currentBinStart - binLength, binLength};
}

} // namespace parkere::backend
