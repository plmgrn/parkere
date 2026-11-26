/**
 * @file digitraffic_sensor_catalog.cpp
 * @brief Implements Digitraffic sensor metadata retrieval.
 */

#include "backend/adapters/tampere/digitraffic_sensor_catalog.hpp"

#include "api/json.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace parkere::backend {

DigitrafficSensorCatalog::DigitrafficSensorCatalog(IHttpClient& http,
                                                   std::array<double, 4> bboxLonLat,
                                                   double maxDistanceKm)
    : http_(http), bbox_(bboxLonLat), maxDistanceKm_(maxDistanceKm) {}

/**
 * @brief Fetches station locations and direction constants within the configured area.
 * @return Directed sensors, or an error for invalid parameters or response data.
 */
Result<std::vector<DirectedSensor>> DigitrafficSensorCatalog::fetchSensors() {
    if (!std::isfinite(maxDistanceKm_) || maxDistanceKm_ < 0.0)
        return Error{Error::Code::InvalidArgument, "Maximum sensor distance must be finite and non-negative"};
    for (const double coordinate : bbox_) {
        if (!std::isfinite(coordinate))
            return Error{Error::Code::InvalidArgument, "Sensor bounding box must be finite"};
    }
    if (bbox_[0] < -180.0 || bbox_[2] > 180.0 || bbox_[1] < -90.0 || bbox_[3] > 90.0
        || bbox_[0] >= bbox_[2] || bbox_[1] >= bbox_[3]) {
        return Error{Error::Code::InvalidArgument, "Sensor bounding box is outside WGS84 or not ordered"};
    }

    const HeaderMap headers{{"Digitraffic-User", "parkere/0.1"}};
    const std::string baseUrl = "https://tie.digitraffic.fi/api/tms/v1";
    const Result<std::string> stationResponse = http_.get(baseUrl + "/stations", headers);
    if (!stationResponse.ok())
        return *stationResponse.error();
    const Result<std::string> constantsResponse =
        http_.get(baseUrl + "/stations/sensor-constants", headers);
    if (!constantsResponse.ok())
        return *constantsResponse.error();

    nlohmann::json stationPayload;
    nlohmann::json constantsPayload;
    try {
        stationPayload = nlohmann::json::parse(*stationResponse.value());
        constantsPayload = nlohmann::json::parse(*constantsResponse.value());
    } catch (const nlohmann::json::parse_error&) {
        return Error{Error::Code::InvalidArgument, "Digitraffic returned malformed sensor JSON"};
    }
    if (!stationPayload.is_object() || !stationPayload.contains("features")
        || !stationPayload["features"].is_array()) {
        return Error{Error::Code::InvalidArgument, "Digitraffic station response has no feature list"};
    }
    if (!constantsPayload.is_object() || !constantsPayload.contains("stations")
        || !constantsPayload["stations"].is_array()) {
        return Error{Error::Code::InvalidArgument, "Digitraffic constants response has no station list"};
    }

    /**
     * @brief Normalizes a numeric or string station ID.
     * @param value JSON station identifier.
     * @return Non-empty representable station ID, or empty for other JSON types.
     */
    const auto stationId = [](const nlohmann::json& value) -> std::optional<std::string> {
        if (value.is_string())
            return value.get<std::string>();
        if (value.is_number_integer() || value.is_number_unsigned())
            return value.dump();
        return std::nullopt;
    };

    std::unordered_map<std::string, double> directionsByStation;
    for (const nlohmann::json& station : constantsPayload["stations"]) {
        if (!station.is_object() || !station.contains("id"))
            return Error{Error::Code::InvalidArgument, "Digitraffic direction entry has no station id"};
        const auto id = stationId(station["id"]);
        if (!id || id->empty())
            return Error{Error::Code::InvalidArgument, "Digitraffic direction entry has an invalid station id"};
        if (!station.contains("sensorConstantValues")
            || !station["sensorConstantValues"].is_array()) {
            continue;
        }

        for (const nlohmann::json& constant : station["sensorConstantValues"]) {
            if (!constant.is_object() || !constant.contains("name") || !constant["name"].is_string())
                return Error{Error::Code::InvalidArgument, "Digitraffic sensor constant is malformed"};
            if (constant["name"] != "Tien_suunta")
                continue;
            if (!constant.contains("value") || !constant["value"].is_number())
                return Error{Error::Code::InvalidArgument, "Digitraffic road direction is not numeric"};
            const double value = constant["value"].get<double>();
            if (!std::isfinite(value))
                return Error{Error::Code::InvalidArgument, "Digitraffic road direction is not finite"};
            directionsByStation[*id] = std::fmod(std::fmod(value, 360.0) + 360.0, 360.0);
        }
    }

    /**
     * @brief Measures the great-circle distance to the clamped bounding-box point.
     * @param lon Longitude in degrees.
     * @param lat Latitude in degrees.
     * @return Approximate distance in kilometres.
     */
    const auto distanceToBoundingBoxKm = [this](double lon, double lat) {
        constexpr double earthRadiusKm = 6371.0;
        constexpr double degreesToRadians = std::numbers::pi / 180.0;
        const double nearestLon = std::clamp(lon, bbox_[0], bbox_[2]);
        const double nearestLat = std::clamp(lat, bbox_[1], bbox_[3]);
        const double lat1 = lat * degreesToRadians;
        const double lat2 = nearestLat * degreesToRadians;
        const double deltaLat = (nearestLat - lat) * degreesToRadians;
        const double deltaLon = (nearestLon - lon) * degreesToRadians;
        const double haversine = std::sin(deltaLat / 2.0) * std::sin(deltaLat / 2.0)
            + std::cos(lat1) * std::cos(lat2)
                * std::sin(deltaLon / 2.0) * std::sin(deltaLon / 2.0);
        return 2.0 * earthRadiusKm * std::asin(std::sqrt(std::clamp(haversine, 0.0, 1.0)));
    };

    std::vector<DirectedSensor> sensors;
    const double unknownHeading = std::numeric_limits<double>::quiet_NaN();
    for (const nlohmann::json& feature : stationPayload["features"]) {
        if (!feature.is_object() || !feature.contains("properties")
            || !feature["properties"].is_object()) {
            return Error{Error::Code::InvalidArgument, "Digitraffic station feature has invalid properties"};
        }
        const nlohmann::json& properties = feature["properties"];
        if (!properties.contains("collectionStatus") || !properties["collectionStatus"].is_string()
            || properties["collectionStatus"] != "GATHERING") {
            continue;
        }
        if (!properties.contains("id") || !feature.contains("geometry")
            || !feature["geometry"].is_object() || !feature["geometry"].contains("coordinates")
            || !feature["geometry"]["coordinates"].is_array()
            || feature["geometry"]["coordinates"].size() < 2) {
            return Error{Error::Code::InvalidArgument, "Digitraffic gathering station has invalid location or id"};
        }

        const auto id = stationId(properties["id"]);
        const nlohmann::json& coordinates = feature["geometry"]["coordinates"];
        if (!id || id->empty() || !coordinates[0].is_number() || !coordinates[1].is_number())
            return Error{Error::Code::InvalidArgument, "Digitraffic gathering station has invalid id or coordinates"};
        const double lon = coordinates[0].get<double>();
        const double lat = coordinates[1].get<double>();
        if (!std::isfinite(lon) || !std::isfinite(lat)
            || lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0) {
            return Error{Error::Code::InvalidArgument, "Digitraffic station is outside WGS84"};
        }
        if (distanceToBoundingBoxKm(lon, lat) > maxDistanceKm_)
            continue;

        const auto direction = directionsByStation.find(*id);
        const double baseHeading =
            direction == directionsByStation.end() ? unknownHeading : direction->second;
        // The math demo treats direction 2 as opposite direction 1 along Tien_suunta.
        const double reverseHeading =
            std::isfinite(baseHeading) ? std::fmod(baseHeading + 180.0, 360.0) : unknownHeading;
        sensors.push_back({*id, 1, {lon, lat}, parkere::math::common::Degrees{baseHeading}});
        sensors.push_back({*id, 2, {lon, lat}, parkere::math::common::Degrees{reverseHeading}});
    }

    return sensors;
}

} // namespace parkere::backend
