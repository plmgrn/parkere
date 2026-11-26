#pragma once

/**
 * @file helsinki_polygon_source.hpp
 * @brief Declares the Helsinki parking-polygon source.
 */

#include <vector>

#include "backend/adapters/helsinki_area_names.hpp"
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
     * @param names Display names keyed by area id; must outlive this source.
     * @note Areas missing from the table use their id as the display name.
     */
    explicit HelsinkiPolygonSource(IHttpClient& http,
                                  const AreaNameTable& names = helsinkiAreaNames());

    /**
     * @brief Fetches Helsinki parking areas.
     * @return Parsed parking areas or an error for an invalid response.
     */
    Result<std::vector<ParkingAreaData>> fetchAreas() override;

private:
    IHttpClient& http_;
    const AreaNameTable& names_;
};

} // namespace parkere::backend