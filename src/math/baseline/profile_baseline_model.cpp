#include "baseline/profile_baseline_model.hpp"

#include "timebase/time_slot.hpp"

#include <utility>

namespace parkere::math::baseline {

ProfileBaselineModel::ProfileBaselineModel(BaselineTable table)
    : table_(std::move(table)) {}

common::Result<stats::Gaussian> ProfileBaselineModel::residentChange(
    const parkere::parking::ParkingPolygon& polygon,
    timebase::TimeBin bin,
    timebase::DayType dayType) const {
    if (bin.length <= std::chrono::seconds::zero()) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "bin length must be positive"};
    }

    // TODO: Confirm that the profile slot width matches the replay cadence.
    const auto entry = table_.find(
        polygon.id,
        dayType,
        timebase::slotOf(bin, bin.length));
    if (entry.ok()) {
        return entry.value()->change;
    }
    if (entry.error()->code == common::Error::Code::MissingData) {
        return stats::Gaussian{0.0, 0.0};
    }
    return *entry.error();
}

}  // namespace parkere::math::baseline
