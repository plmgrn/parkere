#pragma once

/**
 * @file helsinki_polygon_source.hpp
 * @brief Declares the Helsinki parking-polygon source.
 */

#include <vector>

#include "common/logger.hpp"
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
     * @param logger Thread-safe application logger that must outlive this source.
     */
    HelsinkiPolygonSource(IHttpClient& http, ::parkere::common::ILogger& logger);

    /**
     * @brief Fetches Helsinki parking areas.
     * @return Parsed parking areas or an error for an invalid response.
     * @unverified Polygon holes and additional components are not preserved.
     */
    Result<std::vector<ParkingAreaData>> fetchAreas() override;

private:
    IHttpClient& http_;
    /** @brief Injected application logger, which outlives this source. */
    ::parkere::common::ILogger& logger_;
};

} // namespace parkere::backend