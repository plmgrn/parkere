#pragma once

#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_flow_source.hpp"

namespace parkere::backend {

class HelsinkiFlowSource final : public IFlowSource {
public:
    explicit HelsinkiFlowSource(IHttpClient& http);

    Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) override;

private:
    IHttpClient& http_;
};
}  // namespace parkere::backend