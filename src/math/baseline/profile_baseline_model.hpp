#pragma once

#include "baseline/baseline_table.hpp"
#include "baseline/i_baseline_model.hpp"

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace parkere::math::baseline {

/** Selects profile lookup by a containing slot or interpolation between slot centres. */
enum class Interpolation {
    Step,
    Linear
};

/** Resolves the profile day type for a neighboring slot instant. */
using DayTypeResolver = std::function<timebase::DayType(std::chrono::sys_seconds)>;

/**
 * Looks up resident profile levels with optional interpolation between slot centres.
 * Supply a day-type resolver to recognize holidays on neighboring dates.
 */
class ProfileBaselineModel final : public IBaselineModel {
public:
    /**
     * Creates a profile model after validating slot and replay cadence.
     * @param table Indexed profile values.
     * @param slotWidth Profile slot width.
     * @param binLength Replay cadence.
     * @param interpolation Step or linear interpolation, defaulting to linear.
     * @param dayTypeResolver Calendar resolver for neighboring slot instants.
     * @return A configured model or InvalidArgument for incompatible durations.
     */
    [[nodiscard]] static common::Result<std::shared_ptr<const ProfileBaselineModel>> create(
        BaselineTable table,
        std::chrono::seconds slotWidth,
        std::chrono::seconds binLength,
        Interpolation interpolation = Interpolation::Linear,
        DayTypeResolver dayTypeResolver = {});

    /**
     * Returns the profile level or zero when the lookup entry is missing.
     * Use hasEntry to distinguish a missing profile from a stored zero.
     * @param polygon The parking polygon being estimated.
     * @param bin The time interval being estimated.
     * @param dayType The caller-resolved day type for this bin's date.
     * @return The interpolated resident-change Gaussian or an error.
     */
    [[nodiscard]] common::Result<stats::Gaussian> residentChange(
        const parkere::parking::ParkingPolygon& polygon,
        timebase::TimeBin bin,
        timebase::DayType dayType) const override;

    /**
     * Reports whether the table contains the requested profile entry.
     * @param polygonId The parking polygon identifier.
     * @param dayType The profile day type.
     * @param slot The zero-based slot within the day.
     * @return True when the table contains this key.
     */
    [[nodiscard]] bool hasEntry(
        const std::string& polygonId,
        timebase::DayType dayType,
        std::size_t slot) const;

private:
    /**
     * Creates a model with already-validated profile settings.
     * @param table Indexed profile values.
     * @param slotWidth Profile slot width.
     * @param binLength Replay cadence.
     * @param interpolation Step or linear interpolation.
     * @param dayTypeResolver Calendar resolver for neighboring slot instants.
     */
    ProfileBaselineModel(
        BaselineTable table,
        std::chrono::seconds slotWidth,
        std::chrono::seconds binLength,
        Interpolation interpolation,
        DayTypeResolver dayTypeResolver);

    BaselineTable table_;
    std::chrono::seconds slotWidth_;
    std::chrono::seconds binLength_;
    Interpolation interpolation_;
    DayTypeResolver dayTypeResolver_;
};

}  // namespace parkere::math::baseline
