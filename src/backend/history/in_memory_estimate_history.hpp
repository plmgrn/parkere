#pragma once

/**
 * @file in_memory_estimate_history.hpp
 * @brief Declares the bounded in-memory estimate history.
 */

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
    /**
     * @brief Creates a bounded in-memory history.
     * @param maxSnapshots Maximum number of snapshots to retain; zero retains none.
     */
    explicit InMemoryEstimateHistory(std::size_t maxSnapshots);

    /**
     * @brief Stores a snapshot in bin-start order and enforces the configured capacity.
     * @param snapshot Snapshot to store.
     */
    void append(BinSnapshot snapshot) override;

    /**
     * @brief Finds the snapshot whose bin contains a time.
     * @param time Time to look up.
     * @return The matching snapshot with the latest bin start, or empty when none contains time.
     */
    [[nodiscard]] std::optional<BinSnapshot> at(
        std::chrono::system_clock::time_point time) const override;

    /**
     * @brief Finds snapshots whose bins intersect a half-open time range.
     * @param from Inclusive start of the requested range.
     * @param to Exclusive end of the requested range.
     * @return Copies of matching snapshots ordered by start time.
     */
    [[nodiscard]] std::vector<BinSnapshot> range(
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to) const override;

    /**
     * @brief Finds the newest snapshot.
     * @return A copy of the snapshot with the latest bin start, or empty when history is empty.
     */
    [[nodiscard]] std::optional<BinSnapshot> latest() const override;

private:
    std::size_t maxSnapshots_;             //upper bound of stored bins
    std::deque<BinSnapshot> snapshots_;    //ordered by bin start, oldest first
    mutable std::mutex mutex_;             //guards snapshots_ for writer/reader threads
};

} // namespace parkere::backend
