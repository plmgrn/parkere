#pragma once

#include "attribution/directional_kernel_config.hpp"
#include "attribution/i_sensor_polygon_mapper.hpp"

namespace parkere::math::attribution {

/**
 * Maps sensors using the directional distance kernel:
 * d_kj   = distance(sensor, polygon centroid)
 * phi_kj = bearing from sensor to polygon centroid
 * ahead_kj  = max(0, cos(phi_kj - heading))
 * behind_kj = max(0, -cos(phi_kj - heading))
 * rawA_kj = capacity * exp(-d_kj / L) * ahead_kj^m
 * rawD_kj = capacity * exp(-d_kj / L) * behind_kj^m
 * arrival weight   = rawA_kj / (sum over polygons of rawA_kj + E)
 * departure weight = rawD_kj / (sum over polygons of rawD_kj + E)
 */
class DirectionalKernelMapper final : public ISensorPolygonMapper {
public:
    /**
     * Creates the mapper with its kernel configuration.
     * @param config The distance and alignment parameters.
     */
    explicit DirectionalKernelMapper(DirectionalKernelConfig config);

    /**
     * Builds directional kernel weights or returns not implemented.
     * @param sensors Directed measurement points.
     * @param polygons Parking areas to receive weights.
     * @return The constructed weights or an error.
     */
    [[nodiscard]] common::Result<SensorPolygonWeights> build(
        std::span<const traffic::DirectedSensor> sensors,
        std::span<const parkere::parking::ParkingPolygon> polygons) const override;

private:
    DirectionalKernelConfig config_;
};

}  // namespace parkere::math::attribution
