/**
 * @file in_memory_estimate_history.cpp
 * @brief Implements the bounded in-memory estimate history.
 */

#include "backend/history/in_memory_estimate_history.hpp"

#include <algorithm>
#include <utility>

namespace parkere::backend {

/**
 * @brief Creates a bounded in-memory history.
 * @param maxSnapshots Maximum number of snapshots to retain; zero retains none.
 */
InMemoryEstimateHistory::InMemoryEstimateHistory(std::size_t maxSnapshots)
    : maxSnapshots_(maxSnapshots) {}

/**
 * @brief Stores a snapshot in bin-start order and enforces the configured capacity.
 * @param snapshot Snapshot to store.
 */
void InMemoryEstimateHistory::append(BinSnapshot snapshot) {
    const std::lock_guard<std::mutex> lock(mutex_);

    // Locate the insertion point so out-of-order writes remain time ordered.
    const auto position = std::lower_bound(
        snapshots_.begin(), snapshots_.end(), snapshot.bin.start,
        [](const BinSnapshot& item, TimePoint start) {
            return item.bin.start < start;
        });
    if (position != snapshots_.end() && position->bin.start == snapshot.bin.start) {
        *position = std::move(snapshot);
    } else {
        snapshots_.insert(position, std::move(snapshot));
    }

    // Keep only the newest bins, including the zero-capacity case.
    while (snapshots_.size() > maxSnapshots_)
        snapshots_.pop_front();
}

/**
 * @brief Finds the snapshot whose bin contains a time.
 * @param time Time to look up.
 * @return The matching snapshot with the latest bin start, or empty when none contains time.
 */
std::optional<BinSnapshot> InMemoryEstimateHistory::at(
    std::chrono::system_clock::time_point time) const {
    const std::lock_guard<std::mutex> lock(mutex_);

    // Search newest-starting candidates first so overlapping bins remain queryable.
    auto candidate = std::upper_bound(
        snapshots_.begin(), snapshots_.end(), time,
        [](std::chrono::system_clock::time_point value, const BinSnapshot& item) {
            return value < item.bin.start;
        });
    while (candidate != snapshots_.begin()) {
        --candidate;
        if (candidate->bin.start <= time && time < candidate->bin.end())
            return *candidate;
    }
    return std::nullopt;
}

/**
 * @brief Finds snapshots whose bins intersect a half-open time range.
 * @param from Inclusive start of the requested range.
 * @param to Exclusive end of the requested range.
 * @return Copies of matching snapshots ordered by start time.
 */
std::vector<BinSnapshot> InMemoryEstimateHistory::range(
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    std::vector<BinSnapshot> result;
    if (from >= to)
        return result;

    for (const BinSnapshot& snapshot : snapshots_) {
        // Half-open intervals intersect only when each starts before the other's end.
        if (snapshot.bin.start < to && from < snapshot.bin.end())
            result.push_back(snapshot);
    }
    return result;
}

/**
 * @brief Finds the newest snapshot.
 * @return A copy of the snapshot with the latest bin start, or empty when history is empty.
 */
std::optional<BinSnapshot> InMemoryEstimateHistory::latest() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (snapshots_.empty())
        return std::nullopt;
    return snapshots_.back();
}

} // namespace parkere::backend
