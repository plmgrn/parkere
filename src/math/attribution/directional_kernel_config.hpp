#pragma once

namespace parkere::math::attribution {

/** Configures the directional sensor influence kernel. */
struct DirectionalKernelConfig {
    double lengthScaleMeters = 1500.0; // distance decay length in meters
    double angularSharpness = 2.0; // directional concentration, zero ignores direction
    double maxRangeMeters = 5000.0; // maximum sensor-to-centroid distance in meters
    double minRawWeight = 1e-6; // minimum raw influence retained before normalisation
    double capacityFloor = 1.0; // minimum polygon capacity used by the kernel
};

}  // namespace parkere::math::attribution
