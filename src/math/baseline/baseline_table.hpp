/**
 * @file baseline_table.hpp
 * @brief Declares indexed storage for resident profile changes.
 */

#pragma once

#include "baseline/resident_change.hpp"
#include "common/result.hpp"
#include "domain/parking/parking_ids.hpp"

#include <cstddef>
#include <map>
#include <tuple>
#include <vector>

namespace parkere::math::baseline {

/** @brief Stores resident changes indexed by polygon, day type, and time slot. */
class BaselineTable {
public:
    /**
     * @brief Creates a table and its lookup index from resident-change entries.
     * @param entries Resident-change values to index.
     * @throws std::invalid_argument If entries contain duplicate keys.
     */
    explicit BaselineTable(std::vector<ResidentChange> entries);

    /**
     * @brief Finds the entry for a key or reports MissingData.
     * @param polygonId The parking polygon identifier.
     * @param dayType The profile day type.
     * @param slot The zero-based time slot.
     * @return The matching resident change or an error.
     */
    [[nodiscard]] common::Result<ResidentChange> find(
        const parkere::parking::ParkingAreaId& polygonId,
        timebase::DayType dayType,
        std::size_t slot) const;

    /**
     * @brief Reports whether a profile entry exists without substituting a zero value.
     * @param polygonId The parking polygon identifier.
     * @param dayType The profile day type.
     * @param slot The zero-based time slot.
     * @return True when the table contains this key.
     */
    [[nodiscard]] bool hasEntry(
        const parkere::parking::ParkingAreaId& polygonId,
        timebase::DayType dayType,
        std::size_t slot) const;

private:
    using Key = std::tuple<parkere::parking::ParkingAreaId, timebase::DayType, std::size_t>;
    std::map<Key, ResidentChange> entries_;
};

}  // namespace parkere::math::baseline
