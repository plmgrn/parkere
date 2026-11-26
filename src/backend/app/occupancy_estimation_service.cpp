/**
 * @file occupancy_estimation_service.cpp
 * @brief Implements the backend occupancy estimation service.
 */

#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/history/i_estimate_history_store.hpp"
#include "backend/history/occupancy_snapshot.hpp"
#include "backend/ports/i_clock.hpp"
#include "backend/ports/i_day_context_provider.hpp"
#include "backend/ports/i_flow_source.hpp"
#include "backend/ports/i_polygon_source.hpp"
#include "backend/ports/i_sensor_catalog.hpp"
#include "math/attribution/sensor_polygon_weights.hpp"
#include "math/baseline/baseline_table.hpp"
#include "math/baseline/profile_baseline_model.hpp"
#include "math/baseline/resident_change.hpp"
#include "math/engine/estimation_engine.hpp"
#include "math/engine/last_good_flow_store.hpp"
#include "math/engine/step_result.hpp"
#include "math/estimation/accumulating_estimator.hpp"
#include "math/traffic/rate_to_count_normalizer.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>

namespace parkere::backend {

using ::parkere::math::attribution::SensorPolygonWeights;
using ::parkere::math::baseline::BaselineTable;
using ::parkere::math::baseline::Interpolation;
using ::parkere::math::baseline::ProfileBaselineModel;
using ::parkere::math::baseline::ResidentChange;
using ::parkere::math::engine::EstimationEngine;
using ::parkere::math::engine::InMemoryLastGoodFlowStore;
using ::parkere::math::engine::StepResult;
using ::parkere::math::estimation::AccumulatingEstimator;
using ::parkere::math::traffic::RateToCountNormalizer;

OccupancyEstimationService::OccupancyEstimationService(EstimationPorts ports,
                                                       WeightsProvider weights,
                                                       StepInputAssembler assembler,
                                                       EstimateProjector projector,
                                                       IEstimateHistoryStore& history,
                                                       ::parkere::math::engine::EngineConfig engineConfig)
    : ports_(ports),
      weights_(std::move(weights)),
      assembler_(assembler),
      projector_(projector),
      history_(history),
      engineConfig_(engineConfig) {}

OccupancyEstimationService::~OccupancyEstimationService() = default;

/**
 * @brief Loads topology and builds a replacement estimator before publishing it.
 * @return Success, or the first source, configuration, or engine error.
 */
Status OccupancyEstimationService::initialize() {
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto fail = [this](const Error& error) {
        status_.lastError = error.message;
        ++status_.consecutiveFailures;
        return Status{error};
    };

    const Result<std::vector<ParkingAreaData>> areaResult = ports_.polygons.fetchAreas();
    if (!areaResult.ok())
        return fail(*areaResult.error());
    std::vector<ParkingAreaData> nextAreas = *areaResult.value();
    std::vector<ParkingPolygon> nextPolygons;
    nextPolygons.reserve(nextAreas.size());
    for (const ParkingAreaData& area : nextAreas)
        nextPolygons.push_back(area.polygon);

    const Result<std::vector<DirectedSensor>> sensorResult = ports_.sensors.fetchSensors();
    if (!sensorResult.ok())
        return fail(*sensorResult.error());
    std::vector<DirectedSensor> nextSensors = *sensorResult.value();

    const Result<SensorPolygonWeights> weightsResult =
        weights_.weightsFor(nextSensors, nextPolygons);
    if (!weightsResult.ok())
        return fail(*weightsResult.error());

    if (engineConfig_.binLength <= std::chrono::seconds::zero())
        return fail(Error{Error::Code::InvalidArgument, "Engine bin length must be positive"});

    // No baseline dataset is wired yet; an empty table uses the model's zero-change fallback.
    const BaselineTable baselineTable{std::vector<ResidentChange>{}};
    const auto baselineResult = ProfileBaselineModel::create(
        baselineTable,
        ::parkere::math::baseline::ProfileSlotWidth{std::chrono::hours{1}},
        ::parkere::math::baseline::ProfileBinLength{engineConfig_.binLength},
        Interpolation::Step);
    if (!baselineResult.ok())
        return fail(*baselineResult.error());

    const auto engineResult = EstimationEngine::create(
        std::make_shared<RateToCountNormalizer>(),
        *baselineResult.value(),
        std::make_shared<AccumulatingEstimator>(),
        *weightsResult.value(),
        nextPolygons,
        engineConfig_,
        std::make_shared<InMemoryLastGoodFlowStore>());
    if (!engineResult.ok())
        return fail(*engineResult.error());

    auto nextEngine = std::make_unique<EstimationEngine>(*engineResult.value());
    ::parkere::math::engine::EngineState nextState =
        ::parkere::math::engine::EngineState::zeroFor(nextPolygons);
    areas_ = std::move(nextAreas);
    polygons_ = std::move(nextPolygons);
    sensors_ = std::move(nextSensors);
    engine_ = std::move(nextEngine);
    state_ = std::move(nextState);
    status_ = {};
    return {};
}

/**
 * @brief Processes every pending complete bin, using empty flows when a fetch fails.
 * @return Success, or an error that prevented a bin from being processed.
 */
Status OccupancyEstimationService::onTick() {
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto fail = [this](const Error& error) {
        status_.lastError = error.message;
        ++status_.consecutiveFailures;
        return Status{error};
    };
    if (!engine_ || !state_)
        return fail(Error{Error::Code::InvalidArgument, "Estimation service is not initialized"});
    if (engineConfig_.binLength <= std::chrono::seconds::zero())
        return fail(Error{Error::Code::InvalidArgument, "Engine bin length must be positive"});

    const TimeBin latestBin = latestCompleteBin(ports_.clock.now());
    if (status_.lastProcessedBin && latestBin.start <= status_.lastProcessedBin->start)
        return {};

    TimeBin bin = latestBin;
    if (status_.lastProcessedBin) {
        bin = {status_.lastProcessedBin->start + engineConfig_.binLength,
               engineConfig_.binLength};
    }

    while (bin.start <= latestBin.start) {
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
        bin.start += bin.length;
    }

    return {};
}

/**
 * @brief Gets a synchronized snapshot of service health.
 * @return A copy of the current status.
 */
ServiceStatus OccupancyEstimationService::status() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

/**
 * @brief Gets the loaded polygons.
 * @return A synchronized copy of the polygons.
 */
std::vector<ParkingPolygon> OccupancyEstimationService::polygons() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return polygons_;
}

/**
 * @brief Gets the loaded area metadata.
 * @return A synchronized copy of the area metadata.
 */
std::vector<ParkingAreaData> OccupancyEstimationService::areas() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return areas_;
}

/**
 * @brief Gets the loaded directed sensors.
 * @return A synchronized copy of the sensors.
 */
std::vector<DirectedSensor> OccupancyEstimationService::sensors() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return sensors_;
}

/**
 * @brief Finds the newest bin whose end is no later than now.
 * @param now Current time used to determine the complete bin.
 * @return The newest complete bin.
 */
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
