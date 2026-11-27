#pragma once

/**
 * @file directional_kernel_config.hpp
 * @brief Defines configuration values for the directional sensor influence kernel.
 */

namespace parkere::math::attribution {

/**
 * @brief Configures distance, direction, range, threshold, and capacity influence.
 */
struct DirectionalKernelConfig {
    /** @brief Distance decay length in meters; must be finite and positive. */
    double lengthScaleMeters = 1500.0;
    /** @brief Directional concentration; must be finite and nonnegative. */
    double angularSharpness = 2.0;
    /** @brief Maximum sensor-to-centroid distance in meters; must be finite and positive. */
    double maxRangeMeters = 5000.0;
    /** @brief Minimum raw influence retained before normalization; must be finite and nonnegative. */
    double minRawWeight = 1e-6;
    /** @brief Minimum polygon capacity used by the kernel; must be finite and positive. */
    double capacityFloor = 1.0;
};

}  // namespace parkere::math::attribution
