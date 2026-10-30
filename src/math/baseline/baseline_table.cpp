#include "baseline/baseline_table.hpp"

#include <utility>

namespace parkere::math::baseline {

BaselineTable::BaselineTable(std::vector<ResidentChange> entries) {
    for (ResidentChange& entry : entries) {
        Key key{entry.polygonId, entry.dayType, entry.slot};
        entries_.insert_or_assign(std::move(key), std::move(entry));
    }
}

common::Result<ResidentChange> BaselineTable::find(
    const std::string& polygonId,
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

}  // namespace parkere::math::baseline
