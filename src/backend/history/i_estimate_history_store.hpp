#pragma once

/**
 * @file i_estimate_history_store.hpp
 * @brief Declares the estimate history storage interface.
 */

#include <chrono>
#include <optional>
#include <vector>

#include "backend/history/occupancy_snapshot.hpp"

namespace parkere::backend {

/**
 * @brief Time-indexed store of produced estimates.
 *
 * The estimation service is the only writer, the API is the only reader.
 * Implementations MUST be safe for one writer thread and many reader threads.
 */
class IEstimateHistoryStore {
public:
    IEstimateHistoryStore() = default;
    IEstimateHistoryStore(const IEstimateHistoryStore&) = default;
    IEstimateHistoryStore& operator=(const IEstimateHistoryStore&) = default;
    IEstimateHistoryStore(IEstimateHistoryStore&&) = default;
    IEstimateHistoryStore& operator=(IEstimateHistoryStore&&) = default;

    /** @brief Enables destruction through the store interface. */
    virtual ~IEstimateHistoryStore() = default;

    /**
     * @brief Stores a snapshot, replacing any snapshot with the same bin start.
     * @param snapshot Snapshot to store.
     */
    virtual void append(BinSnapshot snapshot) = 0;

    /**
     * @brief Finds the snapshot whose bin contains a time.
     * @param time Time to look up, preserving system-clock precision.
     * @return The matching snapshot with the latest bin start, or empty when none contains time.
     */
    [[nodiscard]] virtual std::optional<BinSnapshot> at(
        std::chrono::system_clock::time_point time) const = 0;

    /**
     * @brief Finds snapshots whose bins intersect a half-open time range.
     * @param from Inclusive start of the requested range, at system-clock precision.
     * @param to Exclusive end of the requested range, at system-clock precision.
     * @return Matching snapshots ordered by bin start.
     */
    [[nodiscard]] virtual std::vector<BinSnapshot> range(
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to) const = 0;

    /**
     * @brief Finds the newest snapshot.
     * @return The snapshot with the latest bin start, or empty when the store is empty.
     */
    [[nodiscard]] virtual std::optional<BinSnapshot> latest() const = 0;
};

} // namespace parkere::backend
