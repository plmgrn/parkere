#pragma once

/**
 * @file helsinki_traffic_source.hpp
 * @brief Declares Helsinki traffic metadata and flow adapters.
 */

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
    /**
     * @brief Creates a source using the supplied HTTP transport.
     * @param http Transport that must outlive this source.
     */
    explicit HelsinkiTrafficSource(IHttpClient& http);

    /**
     * @brief Fetches Helsinki sensor locations and directions.
     * @return Directed sensors or an error for an invalid response.
     */
    Result<std::vector<DirectedSensor>> fetchSensors() override;

    /**
     * @brief Fetches traffic observations matching one bin.
     * @param bin Requested time bin.
     * @return Matching observations or an error for an invalid response.
     */
    Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) override;

private:
    /** @brief A Helsinki counter location used by the hourly-flow endpoint. */
    struct Point {
        Point(int pointId, parkere::geo::GeoPoint pointPosition)
            : id(pointId), position(pointPosition) {}

        int id;
        parkere::geo::GeoPoint position;
    };

    IHttpClient& http_;
    std::vector<Point> points_;
};

} // namespace parkere::backend