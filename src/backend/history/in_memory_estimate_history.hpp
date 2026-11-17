#pragma once

#include <cstddef>
#include <deque>
#include <mutex>

#include "backend/history/i_estimate_history_store.hpp"

namespace parkere::backend {

/**
 * @brief Bounded in-memory history, oldest snapshots are dropped when full.
 */
class InMemoryEstimateHistory final : public IEstimateHistoryStore {
public:
    /** @param maxSnapshots capacity, e.g. 2 days of 5 min bins = 576 */
    explicit InMemoryEstimateHistory(std::size_t maxSnapshots);

    /** Stores a snapshot in bin-start order and enforces the configured capacity. */
    void append(BinSnapshot snapshot) override;

    /** @return the snapshot containing time, or empty when no bin contains it. */
    std::optional<BinSnapshot> at(TimePoint time) const override;

    /** @return copies of snapshots intersecting [from, to), ordered by start time. */
    std::vector<BinSnapshot> range(TimePoint from, TimePoint to) const override;

    /** @return the newest snapshot, or empty when the history is empty. */
    std::optional<BinSnapshot> latest() const override;

private:
    std::size_t maxSnapshots_;             //upper bound of stored bins
    std::deque<BinSnapshot> snapshots_;    //ordered by bin start, oldest first
    mutable std::mutex mutex_;             //guards snapshots_ for writer/reader threads
};

} // namespace parkere::backend
