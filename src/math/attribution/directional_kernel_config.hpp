#pragma once

namespace parkere::math::attribution {

/** Configures the directional sensor influence kernel. 
 * The config is for estimation of traffic based on further
 * away measuring stations + other variables.
 * Intention is that this is a config that can affect what base the calculations
 * take into account. E.g. if there is an incoming traffic jam multiple blocks away, it will soon
 * affect the parking area
*/
struct DirectionalKernelConfig {
    double lengthScaleMeters = 1500.0; // distance decay length in meters
    double angularSharpness = 2.0; // directional concentration, zero ignores direction
    double maxRangeMeters = 5000.0; // maximum sensor-to-centroid distance in meters
    double minRawWeight = 1e-6; // minimum raw influence retained before normalisation
    double capacityFloor = 1.0; // minimum polygon capacity used by the kernel
};

}  // namespace parkere::math::attribution
