/**
 * @file i_baseline_model.hpp
 * @brief Declares the baseline model interface.
 */

#pragma once

#include "common/result.hpp"
#include "domain/parking/parking_polygon.hpp"
#include "stats/gaussian.hpp"
#include "timebase/day_type.hpp"
#include "timebase/time_bin.hpp"

namespace parkere::math::baseline {

/** @brief Supplies resident-related occupancy change for a polygon and time bin. */
class IBaselineModel {
public:
    /** @brief Supports polymorphic destruction through the interface. */
    virtual ~IBaselineModel() = default;

    /** @brief Prevents copying an interface value. */
    IBaselineModel(const IBaselineModel&) = delete;
    /** @brief Prevents copy assignment of an interface value. */
    IBaselineModel& operator=(const IBaselineModel&) = delete;
    IBaselineModel(IBaselineModel&&) = delete;
    IBaselineModel& operator=(IBaselineModel&&) = delete;

    /**
     * @brief Returns resident-related occupancy change for a polygon and time bin.
     * @param polygon The parking polygon being estimated.
     * @param bin The time interval being estimated.
     * @param dayType The profile day type.
     * @return The resident-change Gaussian or an error for invalid or unavailable
     *         data. ProfileBaselineModel represents a missing profile entry as zero.
     */
    [[nodiscard]] virtual common::Result<stats::Gaussian> residentChange(
        const parkere::parking::ParkingPolygon& polygon,
        timebase::TimeBin bin,
        timebase::DayType dayType) const = 0;

protected:
    /** @brief Creates a baseline-model interface. */
    IBaselineModel() = default;
};

}  // namespace parkere::math::baseline
