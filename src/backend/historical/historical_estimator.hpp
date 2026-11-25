#pragma once

#include "backend/historical/historical_traffic_bin.hpp"
#include "backend/history/occupancy_snapshot.hpp"
#include "backend/ports/i_day_context_provider.hpp"

#include <utility>

namespace parkere::backend {

struct HistoricalEstimate {
    BinSnapshot snapshot;
    std::vector<std::pair<std::string, int>> profileSources;
    std::size_t binsWithMissingInputs{0};
    std::vector<std::string> limitations;
};

// Use a dedicated day-context provider and mapper when running concurrently with live updates.
class HistoricalEstimator {
public:
    HistoricalEstimator(const IHistoricalTrafficSource& source,
                        ISensorPolygonMapper& mapper,
                        IDayContextProvider& dayContext,
                        EngineConfig config);

    Result<HistoricalEstimate> calculate(
        TimePoint requestedTime,
        const std::vector<ParkingPolygon>& polygons,
        const std::vector<HistoricalSensorMetadata>& metadata,
        HistoricalYearPolicy policy) const;

private:
    const IHistoricalTrafficSource& source_;
    ISensorPolygonMapper& mapper_;
    IDayContextProvider& dayContext_;
    EngineConfig config_;
};

} // namespace parkere::backend
