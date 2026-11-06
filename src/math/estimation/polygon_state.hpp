#pragma once

#include "stats/gaussian.hpp"

#include <string>

namespace parkere::math::estimation {

/** Stores the cumulative net vehicle change for one polygon. */
struct PolygonState {
    std::string polygonId;
    stats::Gaussian cumulativeNet;
};

}  // namespace parkere::math::estimation
