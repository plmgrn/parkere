#pragma once

/**
 * @file i_sensor_polygon_mapper.hpp
 * @brief Declares the sensor-to-polygon mapper interface.
 */

#include "attribution/sensor_polygon_weights.hpp"
#include "common/result.hpp"
#include "domain/parking/parking_polygon.hpp"
#include "traffic/directed_sensor.hpp"

#include <span>

namespace parkere::math::attribution {

/**
 * @brief Builds sensor-to-polygon arrival and departure weights.
 */
class ISensorPolygonMapper {
public:
    /**
     * @brief Destroys the mapper through the interface.
     */
    virtual ~ISensorPolygonMapper() = default;

    /**
     * @brief Prevents copying an interface value.
     * @param other Interface value to copy.
     */
    ISensorPolygonMapper(const ISensorPolygonMapper& other) = delete;
    /**
     * @brief Prevents copy assignment of an interface value.
     * @param other Interface value to assign.
     * @return A reference to this interface.
     */
    ISensorPolygonMapper& operator=(const ISensorPolygonMapper& other) = delete;
    ISensorPolygonMapper(ISensorPolygonMapper&&) = delete;
    ISensorPolygonMapper& operator=(ISensorPolygonMapper&&) = delete;

    /**
     * @brief Builds weights for sensors and polygons or reports invalid input.
     * @param sensors Directed measurement points with unique ID and direction pairs.
     * @param polygons Parking areas to receive weights.
     * @return The constructed sensor-to-polygon weights or an error.
     */
    [[nodiscard]] virtual common::Result<SensorPolygonWeights> build(
        std::span<const traffic::DirectedSensor> sensors,
        std::span<const parkere::parking::ParkingPolygon> polygons) const = 0;

protected:
    /**
     * @brief Creates a mapper interface.
     */
    ISensorPolygonMapper() = default;
};

}  // namespace parkere::math::attribution
