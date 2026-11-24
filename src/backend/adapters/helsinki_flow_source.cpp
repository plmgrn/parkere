#include "backend/adapters/helsinki_flow_source.hpp"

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
    HelsinkiFlowSource::HelsinkiFlowSource(IHttpClient& http)
        : http_(http) {}
        
    Result<std::vector<RawFlowObservation>> HelsinkiFlowSource::fetchBin(const TimeBin& bin) {
        // TODO: Fetch and parse the finalized Helsinki traffic API response for this bin.
        return Error{
            Error::Code::NotImplemented,
            "Helsinki flow source is not implemented"
        };
    }
}