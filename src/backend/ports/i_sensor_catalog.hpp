#pragma once

/**
 * @file i_sensor_catalog.hpp
 * @brief Declares the backend traffic-sensor catalog interface.
 */

#include <vector>

#include "backend/common/result.hpp"
#include "backend/common/traffic_types.hpp"

namespace parkere::backend {

/**
 * @brief Provides metadata of the directed traffic sensors (position, heading, direction).
 *
 * Semi-static data. Together with the polygons it defines the topology
 * that the sensor-to-polygon weights are built from.
 */
class ISensorCatalog {
public:
    ISensorCatalog() = default;
    ISensorCatalog(const ISensorCatalog&) = default;
    ISensorCatalog& operator=(const ISensorCatalog&) = default;
    ISensorCatalog(ISensorCatalog&&) = default;
    ISensorCatalog& operator=(ISensorCatalog&&) = default;

    /** @brief Destroys the sensor-catalog interface. */
    virtual ~ISensorCatalog() = default;

    /**
     * @brief Fetches the directed traffic sensors.
     * @return one DirectedSensor per sensor and direction. Sensors whose compass heading
     *         is unknown are still returned.
     * @note An unknown heading is represented by NaN in DirectedSensor::headingDeg; the
     *       mapper ignores sensors with non-finite headings.
     * @owner DirectedSensor is defined in domain/traffic/directed_sensor.hpp.
     */
    virtual Result<std::vector<DirectedSensor>> fetchSensors() = 0;
};

} // namespace parkere::backend
