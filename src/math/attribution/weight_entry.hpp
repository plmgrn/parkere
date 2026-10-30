#pragma once

#include <cstddef>

namespace parkere::math::attribution {

/** Associates a polygon index with its normalized attribution weight. */
struct WeightEntry {
    std::size_t polygonIndex;
    double weight;
};

}  // namespace parkere::math::attribution
