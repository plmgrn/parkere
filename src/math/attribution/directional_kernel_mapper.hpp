#pragma once

/**
 * @file directional_kernel_mapper.hpp
 * @brief Declares the directional sensor-to-polygon weight mapper.
 */

#include "attribution/directional_kernel_config.hpp"
#include "attribution/i_sensor_polygon_mapper.hpp"

#include <functional>

namespace parkere::math::attribution {

/**
 * @brief Maps each directed sensor to normalized arrival and departure weights.
 *
 * The kernel multiplies a capacity-scaled exponential distance term by a
 * von Mises-style angular term and optional reachability.
 */
class DirectionalKernelMapper final : public ISensorPolygonMapper {
public:
    /**
     * @brief Calculates a reachability multiplier in the inclusive range [0, 1].
     * @param sensor Directed measurement point.
     * @param direction Opaque direction identity from the directed sensor.
     * @param polygon Parking polygon receiving the influence.
     * @return Reachability multiplier.
     */
    using Reachability = std::function<double(
        const traffic::DirectedSensor& sensor,
        int direction,
        const parkere::parking::ParkingPolygon& polygon)>;

    /**
     * @brief Creates a mapper with default reachability, which assigns multiplier 1.
     * @param config The distance, angular, range, threshold, and capacity settings.
     */
    explicit DirectionalKernelMapper(DirectionalKernelConfig config);

    /**
     * @brief Creates the mapper with a supplied reachability function.
     * @param config The distance, angular, range, threshold, and capacity settings.
     * @param reachability A per-sensor, direction, and polygon multiplier in [0, 1].
     */
    DirectionalKernelMapper(
        DirectionalKernelConfig config,
        Reachability reachability);

    /**
     * @brief Builds normalized arrival and departure weights in input polygon order.
     * @param sensors Directed measurement points with unique ID and direction pairs.
     * @param polygons Parking areas to receive weights.
     * @return Weights, or InvalidArgument for duplicate keys, invalid configuration,
     *         or invalid reachability.
     */
    [[nodiscard]] common::Result<SensorPolygonWeights> build(
        std::span<const traffic::DirectedSensor> sensors,
        std::span<const parkere::parking::ParkingPolygon> polygons) const override;

private:
    const DirectionalKernelConfig config_;
    const Reachability reachability_;
};

}  // namespace parkere::math::attribution
