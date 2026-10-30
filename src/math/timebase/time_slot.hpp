#pragma once

#include "timebase/time_bin.hpp"

#include <chrono>
#include <cstddef>

namespace parkere::math::timebase {

/**
 * Returns the index of the bin start within its day at the requested slot width.
 * @param bin The time bin whose start determines the slot.
 * @param binLength The positive width of one profile slot.
 * @return The zero-based slot index within the day.
 * The caller is responsible for expressing start in the desired local-time basis.
 * binLength must be positive.
 */
[[nodiscard]] inline std::size_t slotOf(const TimeBin& bin, std::chrono::seconds binLength) {
    using namespace std::chrono;
    const auto dayStart = floor<days>(bin.start);
    const auto elapsed = bin.start - dayStart;
    return static_cast<std::size_t>(elapsed.count() / binLength.count());
}

}  // namespace parkere::math::timebase
