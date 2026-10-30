#pragma once

namespace parkere::math::attribution {

/** Configures the directional sensor influence kernel. */
struct DirectionalKernelConfig {
    double decayLengthM = 1000.0; // decay length of the sensor influence
    double alignExponent = 2.0; // exponent applied to directional alignment
    double elsewhereMass = 1.0; // flow mass attributed outside the polygons
};

}  // namespace parkere::math::attribution
