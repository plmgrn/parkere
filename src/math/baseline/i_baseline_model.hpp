#pragma once

#include "common/result.hpp"
#include "domain/parking/parking_polygon.hpp"
#include "stats/gaussian.hpp"
#include "timebase/day_type.hpp"
#include "timebase/time_bin.hpp"

namespace parkere::math::baseline {

/** Supplies resident-related occupancy change for a polygon and time bin. */
class IBaselineModel {
public:
    /** Supports polymorphic destruction through the interface. */
    virtual ~IBaselineModel() = default;

    /** Prevents copying an interface value. */
    IBaselineModel(const IBaselineModel&) = delete;
    /** Prevents copy assignment of an interface value. */
    IBaselineModel& operator=(const IBaselineModel&) = delete;

    /**
     * Returns the resident change or reports unavailable baseline data.
     * @param polygon The parking polygon being estimated.
     * @param bin The time interval being estimated.
     * @param dayType The profile day type.
     * @return The resident-change Gaussian or an error.
     */
    [[nodiscard]] virtual common::Result<stats::Gaussian> residentChange(
        const parkere::parking::ParkingPolygon& polygon,
        timebase::TimeBin bin,
        timebase::DayType dayType) const = 0;

protected:
    /** Creates a baseline-model interface. */
    IBaselineModel() = default;
};

}  // namespace parkere::math::baseline
