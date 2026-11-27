#include "baseline/profile_baseline_model.hpp"

#include "timebase/time_slot.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace parkere::math::baseline {
namespace {

using namespace std::chrono;
constexpr std::int64_t secondsPerDay = std::int64_t{24} * 60 * 60;
constexpr std::int64_t secondsPerWeek = 7 * secondsPerDay;

/**
 * @brief Resolves ordinary weekdays and weekends when no calendar resolver is supplied.
 * @param instant Neighbor slot instant.
 * @return Weekday, Saturday, or SundayOrHoliday based on the civil weekday.
 */
timebase::DayType defaultDayType(std::chrono::sys_seconds instant) {
    const std::chrono::weekday day{std::chrono::floor<std::chrono::days>(instant)};
    if (day.iso_encoding() == 6) {
        return timebase::DayType::Saturday;
    }
    if (day.iso_encoding() == 7) {
        return timebase::DayType::SundayOrHoliday;
    }

    return timebase::DayType::Weekday;
}

/**
 * @brief Computes a nonnegative modulo for weekly and daily slot indices.
 * @param value Signed slot index.
 * @param modulus Positive number of slots in the cycle.
 * @return Wrapped slot index in [0, modulus).
 */
std::int64_t positiveModulo(std::int64_t value, std::int64_t modulus) {
    const std::int64_t remainder = value % modulus;
    return remainder < 0 ? remainder + modulus : remainder;
}

/**
 * @brief Validates profile and replay durations and interpolation mode.
 * @param slotWidth Profile slot width.
 * @param binLength Replay cadence.
 * @param interpolation Interpolation mode.
 * @return True when durations are positive and form whole daily and weekly slots.
 */
bool validProfileConfig(
    ProfileSlotWidth slotWidth,
    ProfileBinLength binLength,
    Interpolation interpolation) {
    if (slotWidth.value <= seconds::zero()
        || binLength.value <= seconds::zero()
        || slotWidth.value.count() % binLength.value.count() != 0
        || secondsPerDay % slotWidth.value.count() != 0
        || secondsPerWeek % slotWidth.value.count() != 0) {
        return false;
    }

    return interpolation == Interpolation::Step || interpolation == Interpolation::Linear;
}

/**
 * @brief Looks up one profile Gaussian, preserving the distinction between absent and zero.
 * @param table Profile table.
 * @param polygonId Polygon identifier.
 * @param dayType Profile day type.
 * @param slot Slot index within the day.
 * @return The stored Gaussian or no value when the entry is missing.
 */
std::optional<stats::Gaussian> lookup(
    const BaselineTable& table,
    const parkere::parking::ParkingAreaId& polygonId,
    timebase::DayType dayType,
    std::size_t slot) {
    const auto entry = table.find(polygonId, dayType, slot);
    if (!entry.ok()) {
        return std::nullopt;
    }

    return entry.value()->change;
}

/**
 * @brief Resolves the day type of a neighboring slot from its own instant.
 * @param instant Neighbor slot instant.
 * @param currentDate Current bin's calendar date.
 * @param currentDayType Caller-resolved type for the current date.
 * @param resolver Calendar resolver for other dates.
 * @return The appropriate day type for the neighbor.
 */
timebase::DayType dayTypeAt(
    std::chrono::sys_seconds instant,
    std::chrono::sys_days currentDate,
    timebase::DayType currentDayType,
    const DayTypeResolver& resolver) {
    if (std::chrono::floor<std::chrono::days>(instant) == currentDate) {
        return currentDayType;
    }

    return resolver(instant);
}

/**
 * @brief Looks up a weekly slot using its unwrapped index and actual center instant.
 * @param unwrappedSlot Slot index relative to the current Monday-based week.
 * @param weekStart Start of the current Monday-based week.
 * @param slotsPerDay Number of profile slots per day.
 * @param table Profile table.
 * @param polygonId Polygon identifier.
 * @param currentDate Current bin's calendar date.
 * @param currentDayType Caller-resolved type for the current date.
 * @param resolver Calendar resolver for neighboring dates.
 * @return The stored Gaussian or no value when the neighboring entry is missing.
 */
std::optional<stats::Gaussian> lookupWeeklySlot(
    std::int64_t unwrappedSlot,
    std::chrono::sys_days weekStart,
    std::int64_t slotsPerDay,
    const BaselineTable& table,
    const parkere::parking::ParkingAreaId& polygonId,
    std::chrono::sys_days currentDate,
    timebase::DayType currentDayType,
    const DayTypeResolver& resolver,
    std::chrono::seconds slotWidth) {
    const std::int64_t weeklySlotCount = secondsPerWeek / slotWidth.count();
    const std::int64_t tableSlot = positiveModulo(unwrappedSlot, weeklySlotCount);
    const std::int64_t slotOfDay = tableSlot % slotsPerDay;
    const auto slotInstant = std::chrono::sys_seconds{weekStart}
        + std::chrono::seconds{
            unwrappedSlot * slotWidth.count() + slotWidth.count() / 2};
    const auto dayType = dayTypeAt(
        slotInstant, currentDate, currentDayType, resolver);

    return lookup(
        table, polygonId, dayType, static_cast<std::size_t>(slotOfDay));
}

/**
 * @brief Creates a zero-valued level when a profile lookup is missing.
 * @param value Optional profile value.
 * @return Stored value or the existing missing-entry zero contract.
 */
stats::Gaussian valueOrZero(const std::optional<stats::Gaussian>& value) {
    return value.value_or(stats::Gaussian{0.0, 0.0});
}

}  // namespace

/**
 * @brief Creates a profile model after validating slot and replay cadence.
 * @param table Indexed profile values.
 * @param slotWidth Profile slot width.
 * @param binLength Replay cadence.
 * @param interpolation Step or linear interpolation.
 * @param dayTypeResolver Calendar resolver for neighboring slot instants.
 * @return A configured model or InvalidArgument for incompatible durations.
 */
common::Result<std::shared_ptr<const ProfileBaselineModel>> ProfileBaselineModel::create(
    BaselineTable table,
    ProfileSlotWidth slotWidth,
    ProfileBinLength binLength,
    Interpolation interpolation,
    DayTypeResolver dayTypeResolver) {
    if (!validProfileConfig(slotWidth, binLength, interpolation)) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "profile slot width " + std::to_string(slotWidth.value.count())
                + " seconds and bin length " + std::to_string(binLength.value.count())
                + " seconds must be positive, slot width must be a whole multiple "
                  "of bin length, and slots must divide a day and week"};
    }

    if (!dayTypeResolver) {
        dayTypeResolver = defaultDayType;
    }

    auto model = std::shared_ptr<const ProfileBaselineModel>(
        new ProfileBaselineModel(
            std::move(table),
            slotWidth,
            binLength,
            interpolation,
            std::move(dayTypeResolver)));
    return model;
}

/**
 * @brief Creates a model with already-validated profile settings.
 * @param table Indexed profile values.
 * @param slotWidth Profile slot width.
 * @param binLength Replay cadence.
 * @param interpolation Step or linear interpolation.
 * @param dayTypeResolver Calendar resolver for neighboring slot instants.
 */
ProfileBaselineModel::ProfileBaselineModel(
    BaselineTable table,
    ProfileSlotWidth slotWidth,
    ProfileBinLength binLength,
    Interpolation interpolation,
    DayTypeResolver dayTypeResolver)
    : table_(std::move(table)),
      slotWidth_(slotWidth.value),
      binLength_(binLength.value),
      interpolation_(interpolation),
      dayTypeResolver_(std::move(dayTypeResolver)) {}

/**
 * @brief Returns whether the table contains the requested profile entry.
 * @param polygonId The parking polygon identifier.
 * @param dayType The profile day type.
 * @param slot The zero-based slot within the day.
 * @return True when the table contains this key.
 */
bool ProfileBaselineModel::hasEntry(
    const parkere::parking::ParkingAreaId& polygonId,
    timebase::DayType dayType,
    std::size_t slot) const {
    return table_.hasEntry(polygonId, dayType, slot);
}

/**
 * @brief Returns the profile level or zero when the lookup entry is missing.
 * @param polygon The parking polygon being estimated.
 * @param bin The time interval being estimated.
 * @param dayType The caller-resolved day type for this bin's date.
 * @return The interpolated resident-change Gaussian or an error.
 */
common::Result<stats::Gaussian> ProfileBaselineModel::residentChange(
    const parkere::parking::ParkingPolygon& polygon,
    timebase::TimeBin bin,
    timebase::DayType dayType) const {
    if (bin.length <= seconds::zero() || bin.length != binLength_) {
        return common::Error{
            common::Error::Code::InvalidArgument,
            "profile replay bin length must equal the configured bin length"};
    }

    const auto currentSlot = timebase::slotOf(bin, slotWidth_);
    const auto stepValue = lookup(table_, polygon.id, dayType, currentSlot);
    if (interpolation_ == Interpolation::Step) {
        return valueOrZero(stepValue);
    }

    const auto currentDate = floor<days>(bin.start);
    const weekday weekdayOfDate{currentDate};
    const auto weekStart = currentDate - days{weekdayOfDate.iso_encoding() - 1};
    const auto secondsIntoDay = (bin.start - currentDate).count();
    const auto secondsIntoWeek =
        (weekdayOfDate.iso_encoding() - 1) * secondsPerDay + secondsIntoDay;
    const double position =
        (static_cast<double>(secondsIntoWeek) - static_cast<double>(slotWidth_.count()) / 2.0)
        / static_cast<double>(slotWidth_.count());
    const double lowerPosition = std::floor(position);
    const auto lowerSlot = static_cast<std::int64_t>(lowerPosition);
    const auto upperSlot = lowerSlot + 1;
    const double fraction = position - lowerPosition;
    const auto slotsPerDay = secondsPerDay / slotWidth_.count();

    //need to fall back to the containing slot when either center has no profile entry
    const auto lowerValue = lookupWeeklySlot(
        lowerSlot,
        weekStart,
        slotsPerDay,
        table_,
        polygon.id,
        currentDate,
        dayType,
        dayTypeResolver_,
        slotWidth_);
    const auto upperValue = lookupWeeklySlot(
        upperSlot,
        weekStart,
        slotsPerDay,
        table_,
        polygon.id,
        currentDate,
        dayType,
        dayTypeResolver_,
        slotWidth_);
    if (!lowerValue || !upperValue) {
        return valueOrZero(stepValue);
    }

    //interpolate both Gaussian parameters as profile levels, without cadence rescaling
    return stats::Gaussian{
        (1.0 - fraction) * lowerValue->mean + fraction * upperValue->mean,
        (1.0 - fraction) * lowerValue->variance + fraction * upperValue->variance};
}

}  // namespace parkere::math::baseline
