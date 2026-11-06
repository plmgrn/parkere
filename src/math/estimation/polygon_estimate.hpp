#pragma once

#include "estimation/provenance.hpp"
#include "stats/gaussian.hpp"
#include "timebase/time_bin.hpp"

#include <string>

namespace parkere::math::estimation {

/** Represents the estimated arrivals, departures, and parking demand for a bin. */
struct PolygonEstimate {
    std::string polygonId;
    timebase::TimeBin bin;
    stats::Gaussian arrivals;
    stats::Gaussian departures;
    stats::Gaussian cumulativeNet;
    stats::Gaussian parkedDemand;
    stats::Gaussian freeSpaces;
    Provenance provenance;
};

}  // namespace parkere::math::estimation
