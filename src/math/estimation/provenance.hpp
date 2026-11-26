/**
 * @file provenance.hpp
 * @brief Declares attribution provenance for polygon estimates.
 */

#pragma once

#include <cstddef>
#include <string>

namespace parkere::math::estimation {

/**
 * @brief Records which input sensors and attribution method informed an estimate.
 */
struct Provenance {
    /** @brief Number of input sensors that contributed to the estimate. */
    std::size_t sensorsUsed;
    /**
     * @brief Fraction of the estimate produced from carried or dropped flows.
     * @note The intended range is 0 to 1.
     */
    double imputedShare;
    /** @brief Name of the sensor-to-polygon mapper used for attribution. */
    std::string mapperName;
};

}  // namespace parkere::math::estimation
