#pragma once

#include <array>
#include <string>
#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_polygon_source.hpp"

namespace parkere::backend {

/**
 * @brief IPolygonSource backed by the City of Tampere GeoServer WFS.
 *
 * Verified in the feasibility run:
 *   url     https://geodata.tampere.fi/geoserver/ows
 *   layer   liikennealueet:pysakointi_pysakointipaikat_polygon_gk24
 *   request service=WFS, version=1.0.0, request=GetFeature, outputFormat=application/json,
 *           srsName=EPSG:4326, bbox="minLon,minLat,maxLon,maxLat,EPSG:4326", maxFeatures=5000
 *   fields  properties.id, properties.paikkamaara (capacity), properties.kohteen_tyyppi (type),
 *           properties.osoite (address), payment restriction schedules and maximum parking time;
 *           geometry is MultiPolygon in lon/lat
 */
class TamperePolygonSource final : public IPolygonSource {
public:
    /**
     * @param http transport used for the WFS request
     * @param bboxLonLat area of interest {minLon, minLat, maxLon, maxLat}
     */
    TamperePolygonSource(IHttpClient& http, std::array<double, 4> bboxLonLat);

    Result<std::vector<ParkingPolygon>> fetchPolygons() override;

private:
    /**
     * @brief Decides whether a kohteen_tyyppi value counts as general parking.
     * Final allow-list: "pysäköintialue" and "pysäköintilaitos".
     * Drop bus areas, taxi, EV charging, motorcycle, disabled-only, and similar special-purpose lots.
     */
    static bool isGeneralParkingType(const std::string& kohteenTyyppi);

    IHttpClient& http_;
    std::array<double, 4> bbox_;
};

} // namespace parkere::backend
