#pragma once

/**
 * @file sensor_polygon_weights.hpp
 * @brief Declares storage and lookup for sensor-to-polygon weights.
 */

#include "attribution/weight_entry.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace parkere::math::attribution {

/**
 * @brief Stores arrival and departure weights keyed by directed sensor identity.
 */
class SensorPolygonWeights {
public:
    /**
     * @brief Identifies a directed sensor by ID and opaque direction identity.
     * @owner This is the canonical sensor-and-direction key type.
     */
    using SensorKey = std::pair<std::string, int>;

    /**
     * @brief Maps directed sensor keys to polygon attribution entries.
     */
    using WeightMap = std::map<SensorKey, std::vector<WeightEntry>>;

    /**
     * @brief Creates weights from arrival and departure maps.
     * @param arrivals Per-sensor arrival weights.
     * @param departures Per-sensor departure weights.
     */
    SensorPolygonWeights(WeightMap arrivals, WeightMap departures);

    /**
     * @brief Returns arrival weights, or an empty list if the sensor is not present.
     * @param sensorId The sensor identifier.
     * @param direction Opaque direction identity from the directed sensor.
     * @return The matching arrival weights.
     */
    [[nodiscard]] const std::vector<WeightEntry>& arrivalsOf(
        const std::string& sensorId, int direction) const;

    /**
     * @brief Returns departure weights, or an empty list if the sensor is not present.
     * @param sensorId The sensor identifier.
     * @param direction Opaque direction identity from the directed sensor.
     * @return The matching departure weights.
     */
    [[nodiscard]] const std::vector<WeightEntry>& departuresOf(
        const std::string& sensorId, int direction) const;

    /**
     * @brief Returns the sorted union of sensor keys appearing in either weight table.
     * @return Every flow expected by at least one directional table.
     */
    [[nodiscard]] std::vector<SensorKey> expectedFlows() const;

private:
    WeightMap arrivals_;
    WeightMap departures_;
};

}  // namespace parkere::math::attribution
