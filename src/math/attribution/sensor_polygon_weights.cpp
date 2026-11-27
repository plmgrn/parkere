#include "attribution/sensor_polygon_weights.hpp"

#include <set>

namespace parkere::math::attribution {
namespace {

const std::vector<WeightEntry> emptyWeights;

/**
 * @brief Finds a directed sensor's entries without modifying the map.
 * @param weights Weight table to search.
 * @param sensorId Sensor identifier.
 * @param direction Opaque direction identity.
 * @return Matching entries, or a shared empty list if the key is absent.
 */
const std::vector<WeightEntry>& findWeights(
    const SensorPolygonWeights::WeightMap& weights,
    const std::string& sensorId,
    int direction) {
    const auto found = weights.find({sensorId, direction});
    return found == weights.end() ? emptyWeights : found->second;
}

}  // namespace

SensorPolygonWeights::SensorPolygonWeights(WeightMap arrivals, WeightMap departures)
    : arrivals_(std::move(arrivals)), departures_(std::move(departures)) {}

const std::vector<WeightEntry>& SensorPolygonWeights::arrivalsOf(
    const std::string& sensorId, int direction) const {
    return findWeights(arrivals_, sensorId, direction);
}

const std::vector<WeightEntry>& SensorPolygonWeights::departuresOf(
    const std::string& sensorId, int direction) const {
    return findWeights(departures_, sensorId, direction);
}

/**
 * @brief Returns the sorted union of sensor keys appearing in either weight table.
 * @return Every flow expected by at least one directional table.
 */
std::vector<SensorPolygonWeights::SensorKey> SensorPolygonWeights::expectedFlows() const {
    std::set<SensorKey> keys;
    for (const auto& [key, entries] : arrivals_) {
        (void)entries;
        keys.insert(key);
    }
    for (const auto& [key, entries] : departures_) {
        (void)entries;
        keys.insert(key);
    }

    return {keys.begin(), keys.end()};
}

}  // namespace parkere::math::attribution
