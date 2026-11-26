/**
 * @file time_bin.hpp
 * @brief Defines fixed time intervals.
 */

#pragma once

#include <chrono>

namespace parkere::math::timebase {

/**
 * @brief Represents a fixed time interval with a start and duration.
 * @note A default-constructed bin is empty and must not be used where a positive duration is required.
 */
struct TimeBin {
    std::chrono::sys_seconds start{};
    std::chrono::seconds length{};

    /**
     * @brief Returns the exclusive end of the interval.
     * @return The timestamp immediately after the interval.
     */
    [[nodiscard]] std::chrono::sys_seconds end() const {
        return start + length;
    }

    /**
     * @brief Reports whether a timestamp is in the half-open interval [start, end).
     * @param t The timestamp to check.
     * @return True if t is in [start, end).
     */
    [[nodiscard]] bool contains(std::chrono::sys_seconds t) const {
        return start <= t && t < end();
    }
};

}  // namespace parkere::math::timebase
