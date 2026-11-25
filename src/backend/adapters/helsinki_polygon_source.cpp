#include "backend/adapters/helsinki_polygon_source.hpp"

#include "backend/common/data_sources.hpp"
#include "api/json.hpp"

#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace parkere::backend {

HelsinkiPolygonSource::HelsinkiPolygonSource(IHttpClient& http,
                                             const AreaNameTable& names)
    : http_(http), names_(names) {}

Result<std::vector<ParkingPolygon>> HelsinkiPolygonSource::fetchPolygons()
{
    const std::string_view firstUrl = HEL_PARKING_DATA_SOURCE;
    std::vector<ParkingPolygon> polygons;
    std::set<std::string> polygonIds;

    std::optional<std::string> nextUrl = std::string(firstUrl);

    while (nextUrl) {
        const Result<std::string> response =
            http_.get(*nextUrl, {{"Accept", "application/json"}});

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

            std::optional<double> capacity;

            if (properties.contains("capacity_estimate")
                && !properties["capacity_estimate"].is_null()) {

                if (!properties["capacity_estimate"].is_number()) {
                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking capacity_estimate is not numeric"
                    };
                }

                const double value =
                    properties["capacity_estimate"].get<double>();

                if (!std::isfinite(value) || value < 0.0) {
                    return Error{
                        Error::Code::InvalidArgument,
                        "Helsinki parking capacity_estimate is invalid"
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

            ParkingPolygon parkingPolygon;
            parkingPolygon.id = id;
            parkingPolygon.centroid = centroid;
            parkingPolygon.capacity = capacity;
            parkingPolygon.vertices = std::move(largestRing);
            // The API has no names; use the pre-generated street address, or a
            // short fallback so the full UUID is never shown to the user.
            const auto name = names_.find(id);
            parkingPolygon.displayName = name != names_.end()
                ? name->second
                : "Parking area " + id.substr(0, 8);
            polygons.push_back(std::move(parkingPolygon));
        }

        // ---------------------------------------------------------------------
        // Pagination
        // ---------------------------------------------------------------------

        if (payload.contains("next")
            && !payload["next"].is_null()) {

            if (!payload["next"].is_string()) {
                return Error{
                    Error::Code::InvalidArgument,
                    "Helsinki parking API returned an invalid next URL"
                };
            }

            nextUrl = payload["next"].get<std::string>();
        } else {
            nextUrl.reset();
        }
    }

    return polygons;
}

} // namespace parkere::backend