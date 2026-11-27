/**
 * @file profile_baseline_model.hpp
 * @brief Declares the profile-based baseline model.
 */

#pragma once

#include "baseline/baseline_table.hpp"
#include "baseline/i_baseline_model.hpp"

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>

namespace parkere::math::baseline {

/** @brief Selects containing-slot lookup or interpolation between slot centres. */
enum class Interpolation {
    /** @brief Uses the profile value for the containing slot. */
    Step,
    /** @brief Interpolates between adjacent profile slot centres. */
    Linear
};

/** @brief Resolves the profile day type for a neighboring slot instant. */
using DayTypeResolver = std::function<timebase::DayType(std::chrono::sys_seconds)>;

/** @brief Width of a slot in the resident profile. */
struct ProfileSlotWidth {
    explicit ProfileSlotWidth(std::chrono::seconds duration) : value(duration) {}
    std::chrono::seconds value;
};

/** @brief Replay bin duration used with the profile. */
struct ProfileBinLength {
    explicit ProfileBinLength(std::chrono::seconds duration) : value(duration) {}
    std::chrono::seconds value;
};

/**
 * @brief Looks up resident profile levels with optional interpolation.
 * @note Supply a day-type resolver to recognize holidays on neighboring dates.
 * @policy The factory returns shared ownership of an immutable model.
 */
class ProfileBaselineModel final : public IBaselineModel {
public:
    /**
     * @brief Creates a profile model after validating slot and replay cadence.
     * @param table Indexed profile values.
     * @param slotWidth Profile slot width.
     * @param binLength Replay cadence.
     * @param interpolation Step or linear interpolation, defaulting to linear.
     * @param dayTypeResolver Calendar resolver for neighboring slot instants.
     * @return A configured model or InvalidArgument for incompatible durations.
     */
    [[nodiscard]] static common::Result<std::shared_ptr<const ProfileBaselineModel>> create(
        BaselineTable table,
        ProfileSlotWidth slotWidth,
        ProfileBinLength binLength,
        Interpolation interpolation = Interpolation::Linear,
        DayTypeResolver dayTypeResolver = {});

    /**
     * @brief Returns the profile level or zero when the lookup entry is missing.
     * @param polygon The parking polygon being estimated.
     * @param bin The time interval being estimated.
     * @param dayType The caller-resolved day type for this bin's date.
     * @return The interpolated resident-change Gaussian or an error.
     * @note Use hasEntry to distinguish a missing profile from a stored zero.
     * @assumption Missing profile entries represent zero resident change.
     * @unverified The domain meaning of zero rather than unavailable data is not confirmed.
     */
    [[nodiscard]] common::Result<stats::Gaussian> residentChange(
        const parkere::parking::ParkingPolygon& polygon,
        timebase::TimeBin bin,
        timebase::DayType dayType) const override;

    /**
     * @brief Reports whether the table contains the requested profile entry.
     * @param polygonId The parking polygon identifier.
     * @param dayType The profile day type.
     * @param slot The zero-based slot within the day.
     * @return True when the table contains this key.
     */
    [[nodiscard]] bool hasEntry(
        const parkere::parking::ParkingAreaId& polygonId,
        timebase::DayType dayType,
        std::size_t slot) const;

private:
    /**
     * @brief Creates a model with already-validated profile settings.
     * @param table Indexed profile values.
     * @param slotWidth Profile slot width.
     * @param binLength Replay cadence.
     * @param interpolation Step or linear interpolation.
     * @param dayTypeResolver Calendar resolver for neighboring slot instants.
     */
    ProfileBaselineModel(
        BaselineTable table,
        ProfileSlotWidth slotWidth,
        ProfileBinLength binLength,
        Interpolation interpolation,
        DayTypeResolver dayTypeResolver);

    BaselineTable table_;
    std::chrono::seconds slotWidth_;
    std::chrono::seconds binLength_;
    Interpolation interpolation_;
    DayTypeResolver dayTypeResolver_;
};

}  // namespace parkere::math::baseline
