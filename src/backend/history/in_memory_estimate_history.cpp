#include "backend/history/in_memory_estimate_history.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace parkere::backend {

InMemoryEstimateHistory::InMemoryEstimateHistory(std::size_t maxSnapshots)
    : maxSnapshots_(maxSnapshots) {}

/** Stores a snapshot in bin-start order and enforces the configured capacity. */
void InMemoryEstimateHistory::append(BinSnapshot snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);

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

/** @return the snapshot containing time, or empty when no bin contains it. */
std::optional<BinSnapshot> InMemoryEstimateHistory::at(TimePoint time) const {
    std::lock_guard<std::mutex> lock(mutex_);

    // The first later bin determines the only possible containing predecessor.
    const auto later = std::upper_bound(
        snapshots_.begin(), snapshots_.end(), time,
        [](TimePoint value, const BinSnapshot& item) {
            return value < item.bin.start;
        });
    if (later == snapshots_.begin())
        return std::nullopt;

    const BinSnapshot& candidate = *std::prev(later);
    if (candidate.bin.start <= time && time < candidate.bin.end())
        return candidate;
    return std::nullopt;
}

/** @return copies of snapshots intersecting [from, to), ordered by start time. */
std::vector<BinSnapshot> InMemoryEstimateHistory::range(TimePoint from, TimePoint to) const {
    std::lock_guard<std::mutex> lock(mutex_);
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

/** @return the newest snapshot, or empty when the history is empty. */
std::optional<BinSnapshot> InMemoryEstimateHistory::latest() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (snapshots_.empty())
        return std::nullopt;
    return snapshots_.back();
}

} // namespace parkere::backend
