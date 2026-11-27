#pragma once

/**
 * @file tampere_polygon_source.hpp
 * @brief Declares the Tampere parking-polygon source.
 */

#include <string>
#include <vector>

#include "ports/i_http_client.hpp"
#include "ports/i_polygon_source.hpp"

namespace parkere::backend {

/**
 * @brief IPolygonSource backed by the City of Tampere GeoServer WFS.
 *
 * Verified in the feasibility run:
 *   url     https://geodata.tampere.fi/geoserver/ows
 *   layer   liikennealueet:pysakointi_pysakointipaikat_polygon_gk24
 *   request service=WFS, version=1.0.0, request=GetFeature, outputFormat=application/json,
 *           srsName=EPSG:4326, maxFeatures=5000
 *   fields  properties.id, properties.paikkamaara (capacity), properties.kohteen_tyyppi (type),
 *           properties.osoite (address), payment restriction schedules and maximum parking time;
 *           geometry is MultiPolygon in lon/lat
 * @unverified Completeness beyond the configured 5000-feature limit is not confirmed.
 */
class TamperePolygonSource final : public IPolygonSource {
public:
    /**
     * @brief Creates a source using the supplied HTTP transport.
     * @param http Transport that must outlive this source.
     */
    explicit TamperePolygonSource(IHttpClient& http);

    /**
     * @brief Fetches general Tampere parking areas.
     * @return Parsed area data or an error for an invalid response.
     * @unverified Polygon holes and additional components are not preserved.
     * @unverified The local ring-area and centroid calculation is not verified
     * against the Math geometry helpers.
     */
    Result<std::vector<ParkingAreaData>> fetchAreas() override;

private:
    /**
     * @brief Decides whether a kohteen_tyyppi value counts as general parking.
     * @param kohteenTyyppi WFS feature type.
     * @return Whether the value is in the accepted general-parking allow-list.
     * Final allow-list: "pysäköintialue" and "pysäköintilaitos".
     * Drop bus areas, taxi, EV charging, motorcycle, disabled-only, and similar special-purpose lots.
     */
    static bool isGeneralParkingType(const std::string& kohteenTyyppi);

    IHttpClient& http_;
};

} // namespace parkere::backend
