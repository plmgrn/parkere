#include "backend/historical/historical_replay.hpp"
#include "backend/app/estimation_engine_factory.hpp"

#include <chrono>
#include <set>
#include <utility>

namespace parkere::backend {

Result<HistoricalReplayResult> replayHistorical(
    const std::vector<StepInput>& steps,
    const std::vector<ParkingPolygon>& polygons,
    const SensorPolygonWeights& weights,
    EngineConfig config) {
    using namespace std::chrono;
    using FlowKey = SensorPolygonWeights::SensorKey;
    if (steps.empty() || polygons.empty())
        return Error{Error::Code::MissingData, "Historical replay needs bins and parking topology"};
    if (config.binLength <= seconds::zero() || config.dailyResetTime < seconds::zero()
        || config.dailyResetTime >= days{1})
        return Error{Error::Code::InvalidArgument, "Invalid historical engine configuration"};

    const auto reset = floor<days>(steps.front().bin.start) + config.dailyResetTime;
    if (reset < steps.front().bin.start || reset >= steps.front().bin.end())
        return Error{Error::Code::MissingData, "Historical replay must start at the configured daily reset"};

    const auto expected = weights.expectedFlows();
    if (expected.empty())
        return Error{Error::Code::MissingData, "No historical sensor weights are available"};
    const std::set<FlowKey> expectedSet{expected.begin(), expected.end()};
    bool usedProfiles = false;
    bool hasMappedInput = false;
    std::size_t missingBins = 0;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const auto& step = steps[i];
        if (step.bin.length != config.binLength
            || (i > 0 && step.bin.start != steps[i - 1].bin.end()))
            return Error{Error::Code::InvalidArgument, "Historical bins must be contiguous and ordered"};
        std::set<FlowKey> usable;
        for (const auto& flow : step.flows) {
            const FlowKey key{flow.sensorId, flow.direction};
            if (!expectedSet.contains(key))
                return Error{Error::Code::InvalidArgument, "Historical input has no matching sensor weights"};
            if (flow.quality == parkere::math::traffic::DataQuality::Ok
                || flow.quality == parkere::math::traffic::DataQuality::Profile) {
                usable.insert(key);
                if (flow.quality == parkere::math::traffic::DataQuality::Profile)
                    usedProfiles = true;
                for (const auto& entry : weights.arrivalsOf(key.first, key.second))
                    hasMappedInput = hasMappedInput || entry.weight > 0.0;
                for (const auto& entry : weights.departuresOf(key.first, key.second))
                    hasMappedInput = hasMappedInput || entry.weight > 0.0;
            }
        }
        if (usable.size() < expectedSet.size())
            ++missingBins;
    }
    if (!hasMappedInput)
        return Error{Error::Code::MissingData, "No historical input can be attributed to parking areas"};

    const auto engine = createDefaultEstimationEngine(weights, polygons, config);
    if (!engine.ok())
        return *engine.error();

    EngineState state = EngineState::zeroFor(polygons);
    StepResult last;
    for (const auto& step : steps) {
        const auto result = engine.value()->step(step, state);
        if (!result.ok())
            return *result.error();
        last = *result.value();
        state = last.state;
    }
    return HistoricalReplayResult{std::move(last), usedProfiles, missingBins};
}

} // namespace parkere::backend
