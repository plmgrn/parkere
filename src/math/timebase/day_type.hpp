#pragma once

namespace parkere::math::timebase {

/** Classifies a day for time-dependent profiles. */
enum class DayType {
    Weekday,
    Saturday,
    SundayOrHoliday
};

}  // namespace parkere::math::timebase
