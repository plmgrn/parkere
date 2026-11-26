/**
 * @file time_slot.hpp
 * @brief Declares the time-bin slot calculation.
 */

#pragma once

#include "timebase/time_bin.hpp"

#include <chrono>
#include <cstddef>
#include <stdexcept>

namespace parkere::math::timebase {

/**
 * @brief Returns the index of a bin's start within its day.
 * @param bin The time bin whose start determines the slot.
 * @param binLength The positive width of one profile slot.
 * @return The zero-based slot index within the day.
 * @throws std::invalid_argument If binLength is not positive.
 * @note The caller must express start in the desired local-time basis.
 */
[[nodiscard]] inline std::size_t slotOf(const TimeBin& bin, std::chrono::seconds binLength) {
    using namespace std::chrono;
    if (binLength <= seconds::zero()) {
        throw std::invalid_argument("bin length must be positive");
    }

    const auto dayStart = floor<days>(bin.start);
    const auto elapsed = bin.start - dayStart;
    return static_cast<std::size_t>(elapsed.count() / binLength.count());
}

}  // namespace parkere::math::timebase
