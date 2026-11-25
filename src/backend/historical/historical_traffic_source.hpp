#pragma once

#include "backend/common/existing_types.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace parkere::backend {

enum class HistoricalYearPolicy {
    SameYear,
    NearestAvailable
};

struct HistoricalPosition {
    double x;
    double y;
    std::string coordinateSystem;
};

struct HistoricalTrafficProfile {
    std::string source;
    std::string description;
    std::string stationId;
    std::string stationName;
    std::optional<int> direction;
    int year;
    int startMinute;
    int durationMinutes;
    double vehiclesPerHour;
    std::optional<HistoricalPosition> position;
};

class IHistoricalTrafficSource {
public:
    virtual ~IHistoricalTrafficSource() = default;

    virtual std::string_view timeZone() const = 0;

    virtual Result<std::vector<HistoricalTrafficProfile>> lookup(
        int year, int localMinute, HistoricalYearPolicy policy) const = 0;
};

} // namespace parkere::backend
