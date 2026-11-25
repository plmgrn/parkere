#include "backend/historical/historical_traffic_bin.hpp"

#include <chrono>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>

namespace parkere::backend {

Result<HistoricalTrafficBin> lookupHistoricalTrafficBin(
    const IHistoricalTrafficSource& source, TimeBin bin, HistoricalYearPolicy policy) {
    using namespace std::chrono;
    if (bin.length <= seconds::zero())
        return Error{Error::Code::InvalidArgument, "Historical bin length must be positive"};
    if (policy != HistoricalYearPolicy::SameYear
        && policy != HistoricalYearPolicy::NearestAvailable)
        return Error{Error::Code::InvalidArgument, "Invalid historical year policy"};

    local_seconds localStart;
    local_seconds localLast;
    try {
        const auto zone = locate_zone(std::string{source.timeZone()});
        localStart = zone->to_local(bin.start);
        localLast = zone->to_local(bin.end() - seconds{1});
    } catch (const std::runtime_error& error) {
        return Error{Error::Code::MissingData,
                     "Cannot resolve historical source time zone: " + std::string{error.what()}};
    }

    const auto localDay = floor<days>(localStart);
    if (floor<days>(localLast) != localDay || localLast - localStart != bin.length - seconds{1})
        return Error{Error::Code::MissingData, "Historical bin crosses a local date or clock change"};

    const int year = static_cast<int>(year_month_day{localDay}.year());
    const auto secondsInDay = duration_cast<seconds>(localStart - localDay);
    const int minute = static_cast<int>(duration_cast<minutes>(secondsInDay).count());
    auto profiles = source.lookup(year, minute, policy);
    if (!profiles.ok())
        return *profiles.error();
    for (const auto& profile : *profiles.value()) {
        if (profile.source.empty() || profile.stationId.empty()
            || profile.year < 1 || profile.year > 9999
            || (policy == HistoricalYearPolicy::SameYear && profile.year != year)
            || profile.startMinute < 0 || profile.startMinute >= 24 * 60
            || profile.durationMinutes <= 0
            || profile.durationMinutes > 24 * 60 - profile.startMinute
            || !std::isfinite(profile.vehiclesPerHour) || profile.vehiclesPerHour < 0.0) {
            return Error{Error::Code::InvalidArgument, "Invalid historical traffic profile"};
        }
        const auto profileStart = minutes{profile.startMinute};
        const auto profileEnd = profileStart + minutes{profile.durationMinutes};
        if (secondsInDay < profileStart || secondsInDay + bin.length > profileEnd)
            return Error{Error::Code::MissingData,
                         "Historical traffic profile does not cover the whole bin"};
    }

    return HistoricalTrafficBin{bin, *profiles.value(), year};
}

Result<HistoricalEngineInputs> adaptHistoricalTrafficBin(
    const HistoricalTrafficBin& bin, const std::vector<HistoricalSensorMetadata>& metadata) {
    if (bin.bin.length <= std::chrono::seconds::zero())
        return Error{Error::Code::InvalidArgument, "Historical bin length must be positive"};

    HistoricalEngineInputs inputs;
    std::set<std::pair<std::string, int>> seen;
    for (const auto& profile : bin.profiles) {
        if (profile.source.empty() || profile.stationId.empty()
            || profile.year < 1 || profile.year > 9999
            || !std::isfinite(profile.vehiclesPerHour) || profile.vehiclesPerHour < 0.0) {
            return Error{Error::Code::InvalidArgument, "Invalid historical traffic profile"};
        }
        if (!profile.direction) {
            inputs.limitations.push_back(profile.stationId + ": direction is unavailable");
            continue;
        }

        const HistoricalSensorMetadata* resolved = nullptr;
        for (const auto& candidate : metadata) {
            if (candidate.source != profile.source || candidate.stationId != profile.stationId
                || candidate.direction != *profile.direction || candidate.year != profile.year)
                continue;
            if (resolved)
                return Error{Error::Code::InvalidArgument, "Duplicate historical sensor metadata"};
            resolved = &candidate;
        }
        if (!resolved) {
            inputs.limitations.push_back(profile.stationId + ": direction heading or position is unavailable");
            continue;
        }
        if (!std::isfinite(resolved->position.lon) || resolved->position.lon < -180.0
            || resolved->position.lon > 180.0 || !std::isfinite(resolved->position.lat)
            || resolved->position.lat < -90.0 || resolved->position.lat > 90.0
            || !std::isfinite(resolved->headingDegrees) || resolved->headingDegrees < 0.0
            || resolved->headingDegrees >= 360.0) {
            return Error{Error::Code::InvalidArgument, "Invalid historical sensor position or heading"};
        }

        const std::string sensorId = std::to_string(profile.source.size()) + ":"
            + profile.source + std::to_string(profile.stationId.size()) + ":"
            + profile.stationId + ":" + std::to_string(profile.year);
        if (!seen.emplace(sensorId, *profile.direction).second)
            return Error{Error::Code::InvalidArgument, "Duplicate historical profile for one sensor"};
        inputs.sensors.push_back({sensorId, *profile.direction, resolved->position,
                                  parkere::math::common::Degrees{resolved->headingDegrees}});
        inputs.flows.push_back({sensorId, *profile.direction, bin.bin,
                                parkere::math::common::RateVehPerHour{profile.vehiclesPerHour},
                                parkere::math::traffic::DataQuality::Profile});
        inputs.profiles.push_back(profile);
    }

    if (bin.profiles.empty())
        inputs.limitations.push_back("No historical traffic profiles for the requested bin");
    return inputs;
}

} // namespace parkere::backend
