/**
 * @file helsinki_polygon_source.cpp
 * @brief Implements the Helsinki parking-polygon source.
 */

#include "backend/adapters/helsinki/helsinki_polygon_source.hpp"

#include "json.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace parkere::backend {

namespace {

constexpr const char* HEL_PARKING_DATA_SOURCE =
    "https://kartta.hel.fi/ws/geoserver/avoindata/wfs?service=WFS&version=2.0.0"
    "&request=GetFeature&typeNames=avoindata%3APysakointipaikat_alue"
    "&outputFormat=application%2Fjson&srsName=EPSG%3A4326&sortBy=id&count=1000";

/** @brief Normalized Helsinki parking category used for filtering. */
enum class ParkingCategory { General, SpecialCar, Excluded, Unknown };

/**
 * @brief Classifies a Helsinki parking category for inclusion and labeling.
 * @param parkingClass Numeric WFS parking class.
 * @param type Textual WFS parking type.
 * @return The normalized category.
 */
ParkingCategory parkingCategory(int parkingClass, const std::string& type)
{
    if (type == "Inva" || type == "Sähköauto" || type == "Taxi"
        || type == "Taksi" || type == "Taxi, lataus" || type == "CD"
        || type == "Virka-auto" || type == "Poliisi"
        || type == "Kaupunginkanslia" || type == "Valtioneuvosto")
        return ParkingCategory::SpecialCar;

    if (type == "Pysäköintikielto" || type == "pysäköintikielto"
        || type == "Pysäyttämiskielto"
        || type == "Sähköpotkulauta" || type == "Polkupyörä"
        || type == "Moottoripyörä" || type == "Kuormauspaikka"
        || type == "Kuorma-auto" || type == "Matkailuliikenne"
        || type == "Kirjastoauto" || type == "Parklet")
        return ParkingCategory::Excluded;

    if (type.empty() || type == "0" || type == "8" || type == "9"
        || type == "henkilöauto, pakettiauto") {
        if (parkingClass >= 1 && parkingClass <= 10)
            return ParkingCategory::General;
        if (parkingClass == 11)
            return ParkingCategory::SpecialCar;
    }
    return ParkingCategory::Unknown;
}

} // namespace

HelsinkiPolygonSource::HelsinkiPolygonSource(
    IHttpClient& http,
    ::parkere::common::ILogger& logger,
    const AreaNameTable& names)
    : http_(http), logger_(logger), names_(names) {}

/**
 * @brief Fetches and converts Helsinki parking polygons.
 * @return Parsed area data or the first transport/validation error.
 */
Result<std::vector<ParkingAreaData>> HelsinkiPolygonSource::fetchAreas()
{
    std::vector<ParkingAreaData> areas;
    std::set<std::string> polygonIds;
    std::set<std::string> unknownCategories;
    std::optional<std::size_t> totalFeatures;
    std::optional<int> lastFeatureId;
    std::size_t offset = 0;
    constexpr std::size_t pageSize = 1000;

    do {
        const Result<std::string> response =
            http_.get(std::string{HEL_PARKING_DATA_SOURCE} + "&startIndex=" + std::to_string(offset),
                      {{"Accept", "application/json"}});

        if (!response.ok())
            return *response.error();

        nlohmann::json payload;

        try {
            payload = nlohmann::json::parse(*response.value());
        } catch (const nlohmann::json::parse_error&) {
            return Error{
                Error::Code::InvalidArgument,
                "Helsinki parking API returned malformed JSON"
            };
        }

        if (!payload.is_object()
            || !payload.contains("type")
            || !payload["type"].is_string()
            || payload["type"] != "FeatureCollection"
            || !payload.contains("features")
            || !payload["features"].is_array()) {

            return Error{
                Error::Code::InvalidArgument,
                "Helsinki parking API response is not a GeoJSON FeatureCollection"
            };
        }

        if (!payload.contains("numberMatched") || !payload["numberMatched"].is_number_unsigned()
            || !payload.contains("numberReturned") || !payload["numberReturned"].is_number_unsigned()) {
            return Error{Error::Code::InvalidArgument, "Helsinki WFS returned invalid feature counts"};
        }
        const auto matched = payload["numberMatched"].get<std::size_t>();
        const auto returned = payload["numberReturned"].get<std::size_t>();
        if ((totalFeatures && *totalFeatures != matched)
            || returned != payload["features"].size()
            || returned > pageSize || offset > matched || returned > matched - offset
            || (returned == 0 && offset < matched)) {
            return Error{Error::Code::InvalidArgument, "Helsinki WFS returned inconsistent feature counts"};
        }
        totalFeatures = matched;

        for (const nlohmann::json& feature : payload["features"]) {
            if (!feature.is_object()) {
                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking feature is not an object"
                };
            }

            // -----------------------------------------------------------------
            // ID
            // -----------------------------------------------------------------

            if (!feature.contains("id")
                || !feature["id"].is_string()) {

                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking feature has no valid id"
                };
            }

            const std::string id = feature["id"].get<std::string>();

            if (id.empty() || !polygonIds.insert(id).second) {
                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking feature has an empty or duplicate id"
                };
            }

            // -----------------------------------------------------------------
            // Properties
            // -----------------------------------------------------------------

            if (!feature.contains("properties")
                || !feature["properties"].is_object()) {

                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking feature has invalid properties"
                };
            }

            const nlohmann::json& properties = feature["properties"];

            if (!properties.contains("id") || !properties["id"].is_number_integer()) {
                return Error{Error::Code::InvalidArgument, "Helsinki WFS feature has invalid numeric id"};
            }
            const auto numericId = properties["id"].get<std::int64_t>();
            if (numericId < 0 || numericId > std::numeric_limits<int>::max()
                || (lastFeatureId && numericId <= *lastFeatureId)) {
                return Error{Error::Code::InvalidArgument, "Helsinki WFS features are not ordered by unique id"};
            }
            lastFeatureId = static_cast<int>(numericId);

            int parkingClass = 0;
            if (properties.contains("luokka") && !properties["luokka"].is_null()) {
                if (!properties["luokka"].is_number_integer())
                    return Error{Error::Code::InvalidArgument, "Helsinki WFS parking class is not an integer"};
                const auto value = properties["luokka"].get<std::int64_t>();
                if (value < 0 || value > std::numeric_limits<int>::max())
                    return Error{Error::Code::InvalidArgument, "Helsinki WFS parking class is invalid"};
                parkingClass = static_cast<int>(value);
            }
            std::string type;
            if (properties.contains("tyyppi") && !properties["tyyppi"].is_null()) {
                if (!properties["tyyppi"].is_string())
                    return Error{Error::Code::InvalidArgument, "Helsinki WFS parking type is not a string"};
                type = properties["tyyppi"].get<std::string>();
            }
            const ParkingCategory category = parkingCategory(parkingClass, type);
            if (category == ParkingCategory::Unknown) {
                unknownCategories.insert("class " + std::to_string(parkingClass) + ", type '" + type + "'");
                continue;
            }
            if (category == ParkingCategory::Excluded)
                continue;

            for (const char* field : {"luokka_nimi", "voimassaolo", "kesto",
                                      "asukaspysakointitunnus"}) {
                const auto value = properties.find(field);
                if (value != properties.end() && !value->is_null() && !value->is_string()) {
                    return Error{Error::Code::InvalidArgument,
                                 std::string("Helsinki WFS field is not a string: ") + field};
                }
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
                const std::string text = value->get<std::string>();
                return text.empty() ? std::nullopt : std::optional<std::string>{text};
            };
            ::parkere::parking::HelsinkiParkingInfo parkingInfo;
            if (parkingClass <= 11) {
                parkingInfo.classification =
                    static_cast<::parkere::parking::HelsinkiParkingClass>(parkingClass);
            }
            parkingInfo.classDescription = optionalString("luokka_nimi");
            parkingInfo.type = optionalString("tyyppi");
            parkingInfo.validHours = optionalString("voimassaolo");
            parkingInfo.duration = optionalString("kesto");
            parkingInfo.residentPermit = optionalString("asukaspysakointitunnus");

            std::optional<double> capacity;

            if (properties.contains("paikat_ala")
                && !properties["paikat_ala"].is_null()) {

                if (!properties["paikat_ala"].is_number()) {
                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking paikat_ala is not numeric"
                    };
                }

                const double value =
                    properties["paikat_ala"].get<double>();

                if (!std::isfinite(value) || value < 0.0) {
                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking paikat_ala is invalid"
                    };
                }

                if (value > 0.0)
                    capacity = value;
            }

            // -----------------------------------------------------------------
            // Geometry
            // -----------------------------------------------------------------

            if (!feature.contains("geometry")
                || !feature["geometry"].is_object()) {

                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking feature has no geometry"
                };
            }

            const nlohmann::json& geometry = feature["geometry"];

            if (!geometry.contains("type")
                || !geometry["type"].is_string()
                || !geometry.contains("coordinates")
                || !geometry["coordinates"].is_array()) {

                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking feature has invalid geometry"
                };
            }

            if (geometry["type"] != "MultiPolygon") {
                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking geometry is not MultiPolygon"
                };
            }

            const nlohmann::json& coordinates =
                geometry["coordinates"];

            if (coordinates.empty()) {
                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking MultiPolygon has no polygons"
                };
            }

            // -----------------------------------------------------------------
            // Parse outer rings and select the largest one.
            // -----------------------------------------------------------------

            std::vector<parkere::geo::GeoPoint> largestRing;
            parkere::geo::GeoPoint centroid{};
            double largestArea = -1.0;

            for (const nlohmann::json& polygon : coordinates) {
                if (!polygon.is_array()
                    || polygon.empty()
                    || !polygon[0].is_array()) {

                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking MultiPolygon has invalid rings"
                    };
                }

                const nlohmann::json& ring = polygon[0];

                if (ring.size() < 4) {
                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking polygon has an invalid outer ring"
                    };
                }

                std::vector<parkere::geo::GeoPoint> vertices;
                vertices.reserve(ring.size() - 1);

                for (const nlohmann::json& coordinate : ring) {
                    if (!coordinate.is_array()
                        || coordinate.size() < 2
                        || !coordinate[0].is_number()
                        || !coordinate[1].is_number()) {

                        return Error{
                            Error::Code::InvalidArgument,
                            "Helsinki parking polygon has an invalid coordinate"
                        };
                    }

                    const double lon =
                        coordinate[0].get<double>();

                    const double lat =
                        coordinate[1].get<double>();

                    if (!std::isfinite(lon)
                        || !std::isfinite(lat)
                        || lon < -180.0
                        || lon > 180.0
                        || lat < -90.0
                        || lat > 90.0) {

                        return Error{
                            Error::Code::InvalidArgument,
                            "Helsinki parking polygon coordinate is outside WGS84"
                        };
                    }

                    vertices.push_back({lon, lat});
                }

                if (vertices.front().lon != vertices.back().lon
                    || vertices.front().lat != vertices.back().lat) {

                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking polygon outer ring is not closed"
                    };
                }

                vertices.pop_back();

                if (vertices.size() < 3) {
                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking polygon outer ring has fewer than three vertices"
                    };
                }

                // -------------------------------------------------------------
                // Shoelace area + centroid.
                // -------------------------------------------------------------

                double twiceArea = 0.0;
                double centroidLonNumerator = 0.0;
                double centroidLatNumerator = 0.0;

                for (std::size_t index = 0;
                     index < vertices.size();
                     ++index) {

                    const auto& current = vertices[index];
                    const auto& next =
                        vertices[(index + 1) % vertices.size()];

                    const double cross =
                        current.lon * next.lat
                        - next.lon * current.lat;

                    twiceArea += cross;

                    centroidLonNumerator +=
                        (current.lon + next.lon) * cross;

                    centroidLatNumerator +=
                        (current.lat + next.lat) * cross;
                }

                if (!std::isfinite(twiceArea)
                    || std::abs(twiceArea) <= 1e-15) {
                    continue;
                }

                const parkere::geo::GeoPoint ringCentroid{
                    centroidLonNumerator / (3.0 * twiceArea),
                    centroidLatNumerator / (3.0 * twiceArea)
                };

                if (!std::isfinite(ringCentroid.lon)
                    || !std::isfinite(ringCentroid.lat)) {

                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking polygon has invalid centroid"
                    };
                }

                const double area = std::abs(twiceArea);

                if (area > largestArea) {
                    largestArea = area;
                    largestRing = std::move(vertices);
                    centroid = ringCentroid;
                }
            }

            if (largestRing.empty()) {
                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking MultiPolygon has no valid outer ring"
                };
            }

            ParkingAreaData area;
            const auto name = names_.find(id);
            area.name = name != names_.end()
                ? name->second
                : id;
            if (category == ParkingCategory::SpecialCar) {
                std::string label = type;
                if (label.empty() && parkingInfo.classDescription)
                    label = *parkingInfo.classDescription;
                if (!label.empty())
                    area.name += " (" + label + ")";
            }
            area.polygon = {
                parkere::parking::ParkingAreaId{id},
                centroid,
                capacity,
                {},
                std::move(largestRing)};
            area.helsinkiParkingInfo = std::move(parkingInfo);
            areas.push_back(std::move(area));
        }

        offset += returned;
    } while (offset < *totalFeatures);

    for (const auto& category : unknownCategories) {
        logger_.log(
            ::parkere::common::LogLevel::Warning,
            "Helsinki WFS skipped unrecognized parking category: " + category);
    }

    return areas;
}

} // namespace parkere::backend