#pragma once

#include "backend/historical/historical_traffic_source.hpp"

namespace parkere::backend {

struct HistoricalTrafficBin {
    TimeBin bin;
    std::vector<HistoricalTrafficProfile> profiles;
    int localYear;
};

// Position and heading must be independently resolved for this source and year.
struct HistoricalSensorMetadata {
    std::string source;
    std::string stationId;
    int direction;
    int year;
    parkere::geo::GeoPoint position;
    double headingDegrees;
};

struct HistoricalEngineInputs {
    std::vector<DirectedSensor> sensors;
    std::vector<RawFlowObservation> flows;
    std::vector<HistoricalTrafficProfile> profiles;
    std::vector<std::string> limitations;
};

Result<HistoricalTrafficBin> lookupHistoricalTrafficBin(
    const IHistoricalTrafficSource& source, TimeBin bin, HistoricalYearPolicy policy);

Result<HistoricalEngineInputs> adaptHistoricalTrafficBin(
    const HistoricalTrafficBin& bin, const std::vector<HistoricalSensorMetadata>& metadata);

} // namespace parkere::backend
