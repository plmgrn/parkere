/**
 * @file weights_provider.cpp
 * @brief Implements cached sensor-to-polygon weight construction.
 */

#include "backend/app/weights_provider.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace parkere::backend {

WeightsProvider::WeightsProvider(ISensorPolygonMapper& mapper)
    : mapper_(mapper) {}

/**
 * @brief Gets cached weights or builds and caches them for new inputs.
 * @param sensors Directed sensors used by the mapper.
 * @param polygons Parking polygons used by the mapper.
 * @return Cached or newly mapped weights, or the mapper error.
 */
Result<SensorPolygonWeights> WeightsProvider::weightsFor(
    const std::vector<DirectedSensor>& sensors,
    const std::vector<ParkingPolygon>& polygons) {
    const std::string key = topologyKey(sensors, polygons);
    if (cached_ && cachedKey_ == key)
        return *cached_;

    const Result<SensorPolygonWeights> result = mapper_.build(sensors, polygons);
    if (!result.ok())
        return *result.error();

    cachedKey_ = key;
    cached_ = *result.value();
    return *cached_;
}

/**
 * @brief Creates an exact key for mapper inputs while preserving polygon order.
 * @param sensors Directed sensors; their order does not affect the key.
 * @param polygons Parking polygons; their order affects weight indices.
 * @return A serialized key representing the supplied topology.
 */
std::string WeightsProvider::topologyKey(const std::vector<DirectedSensor>& sensors,
                                         const std::vector<ParkingPolygon>& polygons) {
    const auto appendText = [](std::ostringstream& stream, const std::string& value) {
        stream << value.size() << ':' << value << ';';
    };
    const auto appendNumber = [](std::ostringstream& stream, double value) {
        stream << std::hex << std::bit_cast<std::uint64_t>(value) << std::dec << ';';
    };
    const auto appendCapacity = [&appendNumber](std::ostringstream& stream,
                                                const std::optional<double>& capacity) {
        stream << capacity.has_value() << ';';
        if (capacity)
            appendNumber(stream, *capacity);
    };

    std::vector<std::string> sensorKeys;
    sensorKeys.reserve(sensors.size());
    for (const DirectedSensor& sensor : sensors) {
        std::ostringstream sensorKey;
        sensorKey.imbue(std::locale::classic());
        appendText(sensorKey, sensor.id);
        sensorKey << sensor.direction << ';';
        appendNumber(sensorKey, sensor.position.lon);
        appendNumber(sensorKey, sensor.position.lat);
        appendNumber(sensorKey, sensor.headingDeg.value());
        sensorKeys.push_back(sensorKey.str());
    }
    std::sort(sensorKeys.begin(), sensorKeys.end());

    std::ostringstream key;
    key.imbue(std::locale::classic());
    for (const std::string& sensorKey : sensorKeys)
        appendText(key, sensorKey);

    // Weight entries contain polygon indices, so polygon order is part of the key.
    for (const ParkingPolygon& polygon : polygons) {
        appendText(key, polygon.id.value());
        appendNumber(key, polygon.centroid.lon);
        appendNumber(key, polygon.centroid.lat);
        appendCapacity(key, polygon.capacity);
        key << polygon.facilities.size() << ';';
        for (const auto& facility : polygon.facilities) {
            appendText(key, facility.name);
            appendCapacity(key, facility.capacity);
        }
        key << polygon.vertices.size() << ';';
        for (const auto& vertex : polygon.vertices) {
            appendNumber(key, vertex.lon);
            appendNumber(key, vertex.lat);
        }
    }
    return key.str();
}

} // namespace parkere::backend
