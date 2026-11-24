#pragma once

#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_flow_source.hpp"
#include "backend/common/data_sources.hpp"

namespace parkere::backend {

class HelsinkiTrafficSource {
public:
    explicit HelsinkiTrafficSource(IHttpClient& http);

    Result<std::vector<RawFlowObservation>>
    fetchBin(const TimeBin& bin);

private:
    IHttpClient& http_;
};

} // namespace parkere::backend