#pragma once

#include "attribution/weight_entry.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace parkere::math::attribution {

/** Stores arrival and departure weights keyed by directed sensor identity. */
class SensorPolygonWeights {
public:
    using SensorKey = std::pair<std::string, int>;
    using WeightMap = std::map<SensorKey, std::vector<WeightEntry>>;

    /**
     * Creates weights from arrival and departure maps.
     * @param arrivals Per-sensor arrival weights.
     * @param departures Per-sensor departure weights.
     */
    SensorPolygonWeights(WeightMap arrivals, WeightMap departures);

    /**
     * Returns arrival weights, or an empty list if the sensor is not present.
     * @param sensorId The sensor identifier.
     * @param direction The sensor direction.
     * @return The matching arrival weights.
     */
    [[nodiscard]] const std::vector<WeightEntry>& arrivalsOf(
        const std::string& sensorId, int direction) const;

    /**
     * Returns departure weights, or an empty list if the sensor is not present.
     * @param sensorId The sensor identifier.
     * @param direction The sensor direction.
     * @return The matching departure weights.
     */
    [[nodiscard]] const std::vector<WeightEntry>& departuresOf(
        const std::string& sensorId, int direction) const;

    /**
     * Returns the sorted union of sensor keys appearing in either weight table.
     * @return Every flow expected by at least one directional table.
     */
    [[nodiscard]] std::vector<SensorKey> expectedFlows() const;

private:
    WeightMap arrivals_;
    WeightMap departures_;
};

}  // namespace parkere::math::attribution
