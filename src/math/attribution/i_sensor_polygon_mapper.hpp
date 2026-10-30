#pragma once

#include "attribution/sensor_polygon_weights.hpp"
#include "common/result.hpp"
#include "domain/parking/parking_polygon.hpp"
#include "traffic/directed_sensor.hpp"

#include <span>

namespace parkere::math::attribution {

/** Builds sensor-to-polygon arrival and departure weights. */
class ISensorPolygonMapper {
public:
    /** Supports polymorphic destruction through the interface. */
    virtual ~ISensorPolygonMapper() = default;

    /** Prevents copying an interface value. */
    ISensorPolygonMapper(const ISensorPolygonMapper&) = delete;
    /** Prevents copy assignment of an interface value. */
    ISensorPolygonMapper& operator=(const ISensorPolygonMapper&) = delete;

    /**
     * Builds weights for sensors and polygons or reports invalid input.
     * @param sensors Directed measurement points.
     * @param polygons Parking areas to receive weights.
     * @return The constructed sensor-to-polygon weights or an error.
     */
    [[nodiscard]] virtual common::Result<SensorPolygonWeights> build(
        std::span<const traffic::DirectedSensor> sensors,
        std::span<const parkere::parking::ParkingPolygon> polygons) const = 0;

protected:
    /** Creates a mapper interface. */
    ISensorPolygonMapper() = default;
};

}  // namespace parkere::math::attribution
