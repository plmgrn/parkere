#pragma once

#include <vector>

#include "backend/ports/i_flow_source.hpp"
#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_sensor_catalog.hpp"

namespace parkere::backend {

/**
 * @brief Helsinki City traffic counters exposed by HRI's LAM API.
 *
 * The endpoint provides point metadata separately from rolling latest-hour data.
 * Cardinal direction names are represented as stable direction identifiers.
 */
class HelsinkiTrafficSource final : public ISensorCatalog, public IFlowSource {
public:
    explicit HelsinkiTrafficSource(IHttpClient& http);

    Result<std::vector<DirectedSensor>> fetchSensors() override;
    Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) override;

private:
    struct Point {
        int id;
        parkere::geo::GeoPoint position;
    };

    IHttpClient& http_;
    std::vector<Point> points_;
};

} // namespace parkere::backend