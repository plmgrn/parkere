#include "backend/adapters/helsinki_traffic_source.hpp"

#include "api/json.hpp"

#include <charconv>
#include <chrono>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace parkere::backend {
    HelsinkiTrafficSource::HelsinkiTrafficSource(IHttpClient& http)
        : http_(http) {}

        /** Fetches API for traffic data */
    Result<std::vector<RawFlowObservation>> HelsinkiTrafficSource::fetchBin(const TimeBin& bin) {
        // Implementation for fetching traffic data
    }
} // namespace parkere::backend