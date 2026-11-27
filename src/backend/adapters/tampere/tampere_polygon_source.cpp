/**
 * @file tampere_polygon_source.cpp
 * @brief Implements the Tampere parking-polygon source.
 */

#include "backend/adapters/tampere/tampere_polygon_source.hpp"

#include "json.hpp"

#include <array>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace parkere::backend {

TamperePolygonSource::TamperePolygonSource(IHttpClient& http)
    : http_(http) {}

/**
 * @brief Fetches WFS GeoJSON and converts general parking features.
 * @return Parsed area data or the first transport/validation error.
 */
Result<std::vector<ParkingAreaData>> TamperePolygonSource::fetchAreas() {
    const std::string url =
        "https://geodata.tampere.fi/geoserver/ows?service=WFS&version=1.0.0"
        "&request=GetFeature&typeName=liikennealueet%3Apysakointi_pysakointipaikat_polygon_gk24"
        "&outputFormat=application%2Fjson&srsName=EPSG%3A4326&maxFeatures=5000";

    const Result<std::string> response = http_.get(url, {{"Accept", "application/json"}});
    if (!response.ok())
        return *response.error();

    nlohmann::json payload;
    try {
        payload = nlohmann::json::parse(*response.value());
    } catch (const nlohmann::json::parse_error&) {
        return Error{Error::Code::InvalidArgument, "Parking WFS returned malformed JSON"};
    }
    if (!payload.is_object() || !payload.contains("type") || !payload["type"].is_string()
        || payload["type"] != "FeatureCollection" || !payload.contains("features")
        || !payload["features"].is_array()) {
        return Error{Error::Code::InvalidArgument, "Parking WFS response is not a GeoJSON FeatureCollection"};
    }

    /**
     * @brief Parses and validates a closed GeoJSON outer ring.
     * @param ring GeoJSON ring value.
     * @return Ring vertices without the repeated closing vertex, or an error.
     */
    const auto parseRing = [](const nlohmann::json& ring)
        -> Result<std::vector<parkere::geo::GeoPoint>> {
        if (!ring.is_array() || ring.size() < 4)
            return Error{Error::Code::InvalidArgument, "Parking polygon has an invalid outer ring"};

        std::vector<parkere::geo::GeoPoint> vertices;
        vertices.reserve(ring.size() - 1);
        for (const nlohmann::json& coordinate : ring) {
            if (!coordinate.is_array() || coordinate.size() < 2
                || !coordinate[0].is_number() || !coordinate[1].is_number()) {
                return Error{Error::Code::InvalidArgument, "Parking polygon has an invalid coordinate"};
            }

            const double lon = coordinate[0].get<double>();
            const double lat = coordinate[1].get<double>();
            if (!std::isfinite(lon) || !std::isfinite(lat)
                || lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0) {
                return Error{Error::Code::InvalidArgument, "Parking polygon coordinate is outside WGS84"};
            }
            vertices.push_back({lon, lat});
        }

        if (vertices.front().lon != vertices.back().lon
            || vertices.front().lat != vertices.back().lat) {
            return Error{Error::Code::InvalidArgument, "Parking polygon outer ring is not closed"};
        }
        vertices.pop_back();
        if (vertices.size() < 3)
            return Error{Error::Code::InvalidArgument, "Parking polygon outer ring has fewer than three vertices"};
        return vertices;
    };

    /**
     * @brief Computes planar shoelace area and centroid for a ring.
     * @param vertices Ring vertices without the closing vertex.
     * @return Absolute doubled area and centroid, or empty for invalid/zero area.
     * @unverified Equivalence with math geo geometry is not established.
     */
    const auto ringAreaAndCentroid = [](const std::vector<parkere::geo::GeoPoint>& vertices)
        -> std::optional<std::pair<double, parkere::geo::GeoPoint>> {
        double twiceArea = 0.0;
        double centroidLonNumerator = 0.0;
        double centroidLatNumerator = 0.0;
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            const auto& current = vertices[index];
            const auto& next = vertices[(index + 1) % vertices.size()];
            const double cross = current.lon * next.lat - next.lon * current.lat;
            twiceArea += cross;
            centroidLonNumerator += (current.lon + next.lon) * cross;
            centroidLatNumerator += (current.lat + next.lat) * cross;
        }
        if (!std::isfinite(twiceArea) || std::abs(twiceArea) <= 1e-15)
            return std::nullopt;

        const parkere::geo::GeoPoint centroid{
            centroidLonNumerator / (3.0 * twiceArea),
            centroidLatNumerator / (3.0 * twiceArea)};
        if (!std::isfinite(centroid.lon) || !std::isfinite(centroid.lat))
            return std::nullopt;
        return std::pair{std::abs(twiceArea), centroid};
    };

    std::vector<ParkingAreaData> areas;
    std::set<std::string> polygonIds;
    for (const nlohmann::json& feature : payload["features"]) {
        if (!feature.is_object() || !feature.contains("properties")
            || !feature["properties"].is_object()) {
            return Error{Error::Code::InvalidArgument, "Parking WFS feature has invalid properties"};
        }

        const nlohmann::json& properties = feature["properties"];
        if (!properties.contains("kohteen_tyyppi") || !properties["kohteen_tyyppi"].is_string())
            return Error{Error::Code::InvalidArgument, "Parking WFS feature has no parking type"};
        if (!isGeneralParkingType(properties["kohteen_tyyppi"].get<std::string>()))
            continue;

        constexpr std::array<const char*, 8> restrictionFields{
            "rajoitustyyppi",
            "suurin_sallittu_pysakointiaika",
            "rajoitus_maksullinen_arkena",
            "rajoitus_maksullinen_lauantaina",
            "rajoitus_maksullinen_sunnuntaina",
            "rajoitus_kiekolla_arkena",
            "rajoitus_kiekolla_lauantaina",
            "rajoitus_kiekolla_sunnuntaina"
        };
        for (const char* field : restrictionFields) {
            const auto value = properties.find(field);
            if (value != properties.end() && !value->is_null() && !value->is_string())
                return Error{Error::Code::InvalidArgument,
                             std::string("Parking WFS restriction is not a string: ") + field};
        }
        /**
         * @brief Reads an optional WFS string property.
         * @param field Property name.
         * @return A non-empty string when present, otherwise empty.
         */
        const auto optionalString = [&properties](const char* field)
            -> std::optional<std::string> {
            const auto value = properties.find(field);
            if (value == properties.end() || value->is_null())
                return std::nullopt;
            return value->get<std::string>();
        };
        ::parkere::parking::ParkingRestrictions restrictions;
        restrictions.type = optionalString("rajoitustyyppi");
        restrictions.maximumStay = optionalString("suurin_sallittu_pysakointiaika");
        restrictions.paidWeekdays = optionalString("rajoitus_maksullinen_arkena");
        restrictions.paidSaturday = optionalString("rajoitus_maksullinen_lauantaina");
        restrictions.paidSunday = optionalString("rajoitus_maksullinen_sunnuntaina");
        restrictions.parkingDiscWeekdays = optionalString("rajoitus_kiekolla_arkena");
        restrictions.parkingDiscSaturday = optionalString("rajoitus_kiekolla_lauantaina");
        restrictions.parkingDiscSunday = optionalString("rajoitus_kiekolla_sunnuntaina");

        if (!properties.contains("id")
            || (!properties["id"].is_string() && !properties["id"].is_number_integer()
                && !properties["id"].is_number_unsigned())) {
            return Error{Error::Code::InvalidArgument, "Parking WFS feature has an invalid id"};
        }
        const std::string id = properties["id"].is_string()
            ? properties["id"].get<std::string>()
            : properties["id"].dump();
        if (id.empty() || !polygonIds.insert(id).second)
            return Error{Error::Code::InvalidArgument, "Parking WFS feature has an empty or duplicate id"};

        std::string name;
        if (properties.contains("osoite") && !properties["osoite"].is_null()) {
            if (!properties["osoite"].is_string())
                return Error{Error::Code::InvalidArgument, "Parking WFS address is not a string"};
            name = properties["osoite"].get<std::string>();
        }

        std::optional<double> capacity;
        if (properties.contains("paikkamaara") && !properties["paikkamaara"].is_null()) {
            if (!properties["paikkamaara"].is_number())
                return Error{Error::Code::InvalidArgument, "Parking WFS capacity is not numeric"};
            const double value = properties["paikkamaara"].get<double>();
            if (!std::isfinite(value) || value < 0.0)
                return Error{Error::Code::InvalidArgument, "Parking WFS capacity is invalid"};
            if (value > 0.0)
                capacity = value;
        }

        if (!feature.contains("geometry") || !feature["geometry"].is_object())
            return Error{Error::Code::InvalidArgument, "Parking WFS feature has no geometry"};
        const nlohmann::json& geometry = feature["geometry"];
        if (!geometry.contains("type") || !geometry["type"].is_string()
            || !geometry.contains("coordinates") || !geometry["coordinates"].is_array()) {
            return Error{Error::Code::InvalidArgument, "Parking WFS feature has invalid geometry"};
        }

        const nlohmann::json& coordinates = geometry["coordinates"];
        std::vector<const nlohmann::json*> outerRings;
        if (geometry["type"] == "Polygon") {
            if (!coordinates.empty() && coordinates[0].is_array())
                outerRings.push_back(&coordinates[0]);
        } else if (geometry["type"] == "MultiPolygon") {
            for (const nlohmann::json& component : coordinates) {
                if (!component.is_array() || component.empty() || !component[0].is_array())
                    return Error{Error::Code::InvalidArgument, "Parking WFS MultiPolygon has invalid rings"};
                outerRings.push_back(&component[0]);
            }
        } else {
            return Error{Error::Code::InvalidArgument, "Parking WFS geometry is not Polygon or MultiPolygon"};
        }
        if (outerRings.empty())
            return Error{Error::Code::InvalidArgument, "Parking WFS polygon has no outer ring"};

        std::vector<parkere::geo::GeoPoint> largestRing;
        parkere::geo::GeoPoint centroid{};
        double largestArea = -1.0;
        for (const nlohmann::json* outerRing : outerRings) {
            const Result<std::vector<parkere::geo::GeoPoint>> parsedRing = parseRing(*outerRing);
            if (!parsedRing.ok())
                return *parsedRing.error();
            const auto areaAndCentroid = ringAreaAndCentroid(*parsedRing.value());
            if (!areaAndCentroid)
                continue;
            if (areaAndCentroid->first > largestArea) {
                largestArea = areaAndCentroid->first;
                largestRing = *parsedRing.value();
                centroid = areaAndCentroid->second;
            }
        }

        ParkingAreaData area;
        area.name = std::move(name);
        area.polygon = {
            parkere::parking::ParkingAreaId{id},
            centroid,
            capacity,
            {},
            std::move(largestRing)};
        area.restrictions = std::move(restrictions);
        areas.push_back(std::move(area));
    }
    return areas;
}

/**
 * @brief Checks whether the WFS category is general parking.
 * @param kohteenTyyppi WFS feature type.
 * @return Whether the value is in the accepted general-parking allow-list.
 */
bool TamperePolygonSource::isGeneralParkingType(const std::string& kohteenTyyppi) {
    return kohteenTyyppi == "pysäköintialue"
        || kohteenTyyppi == "pysäköintilaitos";
}

} // namespace parkere::backend
