#include "backend/historical/historical_estimator.hpp"

#include "backend/app/estimate_projector.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/historical/historical_replay.hpp"

#include <chrono>
#include <map>
#include <set>
#include <utility>

namespace parkere::backend {

HistoricalEstimator::HistoricalEstimator(const IHistoricalTrafficSource& source,
                                         ISensorPolygonMapper& mapper,
                                         IDayContextProvider& dayContext,
                                         EngineConfig config)
    : source_(source), mapper_(mapper), dayContext_(dayContext), config_(config) {}

Result<HistoricalEstimate> HistoricalEstimator::calculate(
    TimePoint requestedTime,
    const std::vector<ParkingPolygon>& polygons,
    const std::vector<HistoricalSensorMetadata>& metadata,
    HistoricalYearPolicy policy) const {
    using namespace std::chrono;
    using SensorKey = SensorPolygonWeights::SensorKey;

    if (polygons.empty())
        return Error{Error::Code::MissingData, "Historical estimation needs parking topology"};
    if (config_.binLength <= seconds::zero() || config_.dailyResetTime < seconds::zero()
        || config_.dailyResetTime >= days{1} || days{1} % config_.binLength != seconds::zero()
        || config_.dailyResetTime % config_.binLength != seconds::zero())
        return Error{Error::Code::InvalidArgument, "Historical reset must align with engine bins"};

    TimePoint reset = floor<days>(requestedTime) + config_.dailyResetTime;
    if (requestedTime < reset)
        reset -= days{1};
    const TimePoint target = reset + ((requestedTime - reset) / config_.binLength) * config_.binLength;

    std::vector<StepInput> steps;
    std::map<SensorKey, DirectedSensor> sensors;
    std::set<std::pair<std::string, int>> profileSources;
    std::set<std::string> limitations{
        "Historical replay uses the current zero initial state and empty baseline.",
        "Historical parking topology and capacity may differ from the current topology."};

    for (TimePoint start = reset; start <= target; start += config_.binLength) {
        const TimeBin bin{start, config_.binLength};
        const auto profiles = lookupHistoricalTrafficBin(source_, bin, policy);
        if (!profiles.ok())
            return *profiles.error();
        const auto inputs = adaptHistoricalTrafficBin(*profiles.value(), metadata);
        if (!inputs.ok())
            return *inputs.error();
        limitations.insert(inputs.value()->limitations.begin(), inputs.value()->limitations.end());
        for (const auto& profile : inputs.value()->profiles) {
            profileSources.emplace(profile.source, profile.year);
            if (!profile.description.empty())
                limitations.insert(profile.description);
            if (profile.year != profiles.value()->localYear)
                limitations.insert("Some profiles come from a different year than the requested bin.");
        }
        for (const auto& sensor : inputs.value()->sensors) {
            const SensorKey key{sensor.id, sensor.direction};
            const auto [found, inserted] = sensors.emplace(key, sensor);
            if (!inserted
                && (found->second.position.lon != sensor.position.lon
                    || found->second.position.lat != sensor.position.lat
                    || found->second.headingDeg.value() != sensor.headingDeg.value()))
                return Error{Error::Code::InvalidArgument, "Historical sensor metadata changes during replay"};
        }
        const auto dayType = dayContext_.dayTypeFor(bin);
        if (!dayType.ok())
            return *dayType.error();
        steps.push_back(StepInputAssembler{}.assemble(inputs.value()->flows, bin, *dayType.value()));
    }

    std::vector<DirectedSensor> sensorList;
    sensorList.reserve(sensors.size());
    for (const auto& entry : sensors)
        sensorList.push_back(entry.second);
    if (sensorList.empty())
        return Error{Error::Code::MissingData,
                     "No historical profiles have usable direction and position metadata"};

    WeightsProvider weightsProvider{mapper_};
    const auto weights = weightsProvider.weightsFor(sensorList, polygons);
    if (!weights.ok())
        return *weights.error();
    const auto replay = replayHistorical(steps, polygons, *weights.value(), config_);
    if (!replay.ok())
        return *replay.error();

    BinSnapshot snapshot = EstimateProjector{}.project(replay.value()->lastStep.estimates, polygons);
    std::vector<bool> attributed(polygons.size(), false);
    for (const auto& step : steps) {
        for (const auto& flow : step.flows) {
            for (const auto& entry : weights.value()->arrivalsOf(flow.sensorId, flow.direction))
                if (entry.weight > 0.0 && entry.polygonIndex < attributed.size())
                    attributed[entry.polygonIndex] = true;
            for (const auto& entry : weights.value()->departuresOf(flow.sensorId, flow.direction))
                if (entry.weight > 0.0 && entry.polygonIndex < attributed.size())
                    attributed[entry.polygonIndex] = true;
        }
    }
    for (std::size_t i = 0; i < snapshot.polygons.size(); ++i) {
        if (!attributed[i])
            snapshot.polygons[i].score.reset();
    }
    if (replay.value()->binsWithMissingInputs > 0)
        limitations.insert("Some historical engine bins have missing inputs.");

    return HistoricalEstimate{
        std::move(snapshot),
        {profileSources.begin(), profileSources.end()},
        replay.value()->binsWithMissingInputs,
        {limitations.begin(), limitations.end()}};
}

} // namespace parkere::backend
