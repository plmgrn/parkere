#pragma once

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
    virtual ~IEstimateHistoryStore() = default;

    /** @brief Stores the snapshot of a bin, replacing an existing snapshot of the same bin. */
    virtual void append(BinSnapshot snapshot) = 0;

    /** @return the snapshot whose bin contains the time, or empty if outside stored history. */
    virtual std::optional<BinSnapshot> at(TimePoint time) const = 0;

    /** @return snapshots with bins intersecting [from, to), ordered by time. */
    virtual std::vector<BinSnapshot> range(TimePoint from, TimePoint to) const = 0;

    /** @return the newest snapshot, or empty if nothing was stored yet. */
    virtual std::optional<BinSnapshot> latest() const = 0;
};

} // namespace parkere::backend
