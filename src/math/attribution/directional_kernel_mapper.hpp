#pragma once

#include "attribution/directional_kernel_config.hpp"
#include "attribution/i_sensor_polygon_mapper.hpp"

#include <functional>

namespace parkere::math::attribution {

/**
 * Maps each directed sensor to normalized arrival and departure weights.
 * The kernel multiplies a capacity-scaled exponential distance term by a
 * von Mises-style angular term and optional reachability.
 */
class DirectionalKernelMapper final : public ISensorPolygonMapper {
public:
    /** Calculates a reachability multiplier in the inclusive range [0, 1]. */
    using Reachability = std::function<double(
        const traffic::DirectedSensor&,
        int,
        const parkere::parking::ParkingPolygon&)>;

    /**
     * Creates a mapper with default reachability, which assigns multiplier 1.
     * @param config The distance, angular, range, threshold, and capacity settings.
     */
    explicit DirectionalKernelMapper(DirectionalKernelConfig config);

    /**
     * Creates the mapper with a supplied reachability function.
     * @param config The distance, angular, range, threshold, and capacity settings.
     * @param reachability A per-sensor, direction, and polygon multiplier in [0, 1].
     */
    DirectionalKernelMapper(
        DirectionalKernelConfig config,
        Reachability reachability);

    /**
     * Builds normalized arrival and departure weights in input polygon order.
     * @param sensors Directed measurement points.
     * @param polygons Parking areas to receive weights.
     * @return Weights or InvalidArgument for invalid configuration or reachability.
     */
    [[nodiscard]] common::Result<SensorPolygonWeights> build(
        std::span<const traffic::DirectedSensor> sensors,
        std::span<const parkere::parking::ParkingPolygon> polygons) const override;

private:
    const DirectionalKernelConfig config_;
    const Reachability reachability_;
};

}  // namespace parkere::math::attribution
