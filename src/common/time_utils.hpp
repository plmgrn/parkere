/**
 * @file time_utils.hpp
 * @brief Defines shared system-clock and process-local time conversions.
 */

#pragma once

#include <chrono>
#include <ctime>
#include <stdexcept>

namespace parkere::common::time {

/**
 * @brief Converts Unix epoch milliseconds to the system-clock time point.
 * @param milliseconds Duration since the Unix epoch, measured in milliseconds.
 * @return The corresponding system-clock time point at native clock precision.
 * @owner This is the single millisecond-epoch conversion for the application.
 */
[[nodiscard]] inline std::chrono::system_clock::time_point fromUnixMilliseconds(
    std::chrono::milliseconds milliseconds)
{
    return std::chrono::system_clock::time_point(
        std::chrono::duration_cast<std::chrono::system_clock::duration>(milliseconds));
}

/**
 * @brief Converts a system-clock time point to process-local calendar fields.
 * @param time System-clock time point to convert.
 * @param local Receives the calendar fields when conversion succeeds.
 * @return True if the platform conversion succeeds.
 * @owner This is the single system-time-to-local-calendar conversion.
 * @policy Uses the process local time zone through the platform C runtime.
 * @unverified Ambiguous local times follow the platform C runtime's DST rules.
 */
[[nodiscard]] inline bool toLocalCalendarTime(
    std::chrono::system_clock::time_point time,
    std::tm& local)
{
    const std::time_t value = std::chrono::system_clock::to_time_t(time);
#ifdef _WIN32
    return localtime_s(&local, &value) == 0;
#else
    return localtime_r(&value, &local) != nullptr;
#endif
}

/**
 * @brief Converts a local calendar date to its local-midnight system time.
 * @param localDate Local calendar date; its time-of-day fields are ignored.
 * @return The system-clock time point for local midnight.
 * @throws std::runtime_error If the platform cannot determine local midnight.
 * @owner This is the single local-calendar-midnight conversion.
 * @policy Sets `tm_isdst` to -1 so the platform C runtime resolves local time.
 * @unverified DST boundary resolution follows the platform C runtime.
 */
[[nodiscard]] inline std::chrono::system_clock::time_point localMidnight(
    std::tm localDate)
{
    localDate.tm_hour = 0;
    localDate.tm_min = 0;
    localDate.tm_sec = 0;
    localDate.tm_isdst = -1;
    const std::time_t value = std::mktime(&localDate);
    if (value == static_cast<std::time_t>(-1))
        throw std::runtime_error("Unable to determine local calendar-day boundary");
    return std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        std::chrono::system_clock::from_time_t(value));
}

}  // namespace parkere::common::time
