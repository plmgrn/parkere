#include "attribution/sensor_polygon_weights.hpp"

namespace parkere::math::attribution {
namespace {

const std::vector<WeightEntry> emptyWeights;

/** Finds a directed sensor's entries without modifying the map. */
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

}  // namespace parkere::math::attribution
