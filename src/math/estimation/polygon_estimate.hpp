/**
 * @file polygon_estimate.hpp
 * @brief Declares the estimated result for one polygon and time bin.
 */

#pragma once

#include "estimation/provenance.hpp"
#include "stats/gaussian.hpp"
#include "timebase/time_bin.hpp"
#include "domain/parking/parking_ids.hpp"

namespace parkere::math::estimation {

/**
 * @brief Represents estimated arrivals, departures, and parking demand for a bin.
 */
struct PolygonEstimate {
    /** @brief Identifier of the parking polygon. @policy Refers to ParkingAreaId. */
    parkere::parking::ParkingAreaId polygonId;
    /** @brief Time interval represented by this estimate. */
    timebase::TimeBin bin;
    /** @brief Estimated vehicles arriving during the bin. */
    stats::Gaussian arrivals;
    /** @brief Estimated vehicles departing during the bin. */
    stats::Gaussian departures;
    /** @brief Cumulative net vehicle change at the end of the bin. */
    stats::Gaussian cumulativeNet;
    /** @brief Estimated parked vehicle demand at the end of the bin. */
    stats::Gaussian parkedDemand;
    /** @brief Estimated free space at the end of the bin. */
    stats::Gaussian freeSpaces;
    /** @brief Attribution information for this estimate. */
    Provenance provenance;
};

}  // namespace parkere::math::estimation
