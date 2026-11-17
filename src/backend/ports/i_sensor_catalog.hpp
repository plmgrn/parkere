#pragma once

#include <vector>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Provides metadata of the directed traffic sensors (position, heading, direction).
 *
 * Semi-static data. Together with the polygons it defines the topology
 * that the sensor-to-polygon weights are built from.
 */
class ISensorCatalog {
public:
    virtual ~ISensorCatalog() = default;

    /**
     * @return one DirectedSensor per sensor and direction. Sensors whose compass heading
     *         is unknown are still returned, the mapper decides how to treat them.
     */
    virtual Result<std::vector<DirectedSensor>> fetchSensors() = 0;
};

} // namespace parkere::backend
