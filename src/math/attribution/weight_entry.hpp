#pragma once

/**
 * @file weight_entry.hpp
 * @brief Defines a polygon index and its attribution weight.
 */

#include <cstddef>

namespace parkere::math::attribution {

/**
 * @brief Associates a polygon index with its normalized attribution weight.
 */
struct WeightEntry {
    /** @brief Index into the polygon input sequence. */
    std::size_t polygonIndex;
    /** @brief Normalized attribution weight. */
    double weight;
};

}  // namespace parkere::math::attribution
