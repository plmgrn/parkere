#pragma once

#include "baseline/baseline_table.hpp"
#include "baseline/i_baseline_model.hpp"

namespace parkere::math::baseline {

/** Looks up a resident profile and uses zero change when its entry is missing. */
class ProfileBaselineModel final : public IBaselineModel {
public:
    /**
     * Creates a profile model from its baseline table.
     * @param table The indexed profile values.
     */
    explicit ProfileBaselineModel(BaselineTable table);

    /**
     * Returns the matching profile or a zero Gaussian when no entry exists.
     * @param polygon The parking polygon being estimated.
     * @param bin The time interval being estimated.
     * @param dayType The profile day type.
     * @return The resident-change Gaussian, or an error other than missing data.
     */
    [[nodiscard]] common::Result<stats::Gaussian> residentChange(
        const parkere::parking::ParkingPolygon& polygon,
        timebase::TimeBin bin,
        timebase::DayType dayType) const override;

private:
    BaselineTable table_;
};

}  // namespace parkere::math::baseline
