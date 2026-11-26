#pragma once

/**
 * @file i_day_context_provider.hpp
 * @brief Declares the backend day-context interface.
 */

#include "backend/common/result.hpp"
#include "backend/common/time_types.hpp"

namespace parkere::backend {

/**
 * @brief Classifies a time bin into a DayType (weekday, holiday, etc.) in LOCAL time.
 *
 * Keeps all time zone and holiday knowledge out of the engine and the baseline model.
 */
class IDayContextProvider {
public:
    IDayContextProvider() = default;
    IDayContextProvider(const IDayContextProvider&) = default;
    IDayContextProvider& operator=(const IDayContextProvider&) = default;
    IDayContextProvider(IDayContextProvider&&) = default;
    IDayContextProvider& operator=(IDayContextProvider&&) = default;

    /** @brief Destroys the day-context provider interface. */
    virtual ~IDayContextProvider() = default;

    /**
     * @brief Gets the day classification for a time bin.
     * @param bin The time bin to classify.
     * @return The day type that applies to the bin.
     */
    virtual Result<DayType> dayTypeFor(const TimeBin& bin) = 0;
};

} // namespace parkere::backend
