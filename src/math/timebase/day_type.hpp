/**
 * @file day_type.hpp
 * @brief Defines day classifications for time-dependent profiles.
 */

#pragma once

namespace parkere::math::timebase {

/**
 * @brief Classifies a day for time-dependent profiles.
 */
enum class DayType {
    Weekday,
    Saturday,
    SundayOrHoliday
};

}  // namespace parkere::math::timebase
