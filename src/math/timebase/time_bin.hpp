#pragma once

#include <chrono>

namespace parkere::math::timebase {

/** Represents a fixed time interval with a start and duration. */
struct TimeBin {
    std::chrono::sys_seconds start;
    std::chrono::seconds length;

    /** @return The exclusive end of the interval. */
    [[nodiscard]] std::chrono::sys_seconds end() const {
        return start + length;
    }

    /**
     * Reports whether t is in the half-open interval [start, end).
     * @param t The timestamp to check.
     * @return True if t is in [start, end).
     */
    [[nodiscard]] bool contains(std::chrono::sys_seconds t) const {
        return start <= t && t < end();
    }
};

}  // namespace parkere::math::timebase
