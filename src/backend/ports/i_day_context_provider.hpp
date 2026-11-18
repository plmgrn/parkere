#pragma once

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Classifies a time bin into a DayType (weekday, holiday, etc.) in LOCAL time.
 *
 * Keeps all time zone and holiday knowledge out of the engine and the baseline model.
 */
class IDayContextProvider {
public:
    virtual ~IDayContextProvider() = default;

    /** @return the DayType that applies to the given bin. */
    virtual Result<DayType> dayTypeFor(const TimeBin& bin) = 0;
};

} // namespace parkere::backend
