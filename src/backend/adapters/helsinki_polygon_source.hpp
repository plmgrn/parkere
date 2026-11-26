#pragma once

/**
 * @file helsinki_polygon_source.hpp
 * @brief Declares the Helsinki parking-polygon source.
 */

#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_polygon_source.hpp"

namespace parkere::backend {

/**
 * @brief IPolygonSource backed by Helsinki's parking-area WFS.
 */
class HelsinkiPolygonSource final : public IPolygonSource {
public:
    /**
     * @brief Creates a source using the supplied HTTP transport.
     * @param http Transport that must outlive this source.
     */
    explicit HelsinkiPolygonSource(IHttpClient& http);

    /**
     * @brief Fetches Helsinki parking areas.
     * @return Parsed parking areas or an error for an invalid response.
     */
    Result<std::vector<ParkingAreaData>> fetchAreas() override;

private:
    IHttpClient& http_;
};

} // namespace parkere::backend