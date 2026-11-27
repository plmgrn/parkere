#include "baseline/baseline_table.hpp"

#include <stdexcept>
#include <utility>

namespace parkere::math::baseline {

BaselineTable::BaselineTable(std::vector<ResidentChange> entries) {
    for (ResidentChange& entry : entries) {
        Key key{entry.polygonId, entry.dayType, entry.slot};
        const bool inserted =
            entries_.emplace(std::move(key), std::move(entry)).second;
        if (!inserted) {
            throw std::invalid_argument("duplicate baseline entry");
        }
    }
}

common::Result<ResidentChange> BaselineTable::find(
    const parkere::parking::ParkingAreaId& polygonId,
    timebase::DayType dayType,
    std::size_t slot) const {
    const auto found = entries_.find({polygonId, dayType, slot});
    if (found == entries_.end()) {
        return common::Error{
            common::Error::Code::MissingData,
            "baseline entry not found"};
    }
    return found->second;
}

/**
 * @brief Reports whether a profile entry exists without substituting a zero value.
 * @param polygonId The parking polygon identifier.
 * @param dayType The profile day type.
 * @param slot The zero-based time slot.
 * @return True when the table contains this key.
 */
bool BaselineTable::hasEntry(
    const parkere::parking::ParkingAreaId& polygonId,
    timebase::DayType dayType,
    std::size_t slot) const {
    return entries_.contains({polygonId, dayType, slot});
}

}  // namespace parkere::math::baseline
