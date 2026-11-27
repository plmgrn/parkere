/**
 * @file facility_occupancy_policy.hpp
 * @brief Defines the shared facility occupancy classification policy.
 */

#pragma once

namespace parkere::common {

/**
 * @brief Facility occupancy levels shown by the View.
 * @owner This is the single definition of facility occupancy result levels.
 */
enum class FacilityOccupancyLevel : int {
    /** @brief The facility report is unavailable or invalid. */
    Unknown = 0,
    /** @brief Occupancy is below the filling-up threshold. */
    LikelyFree = 1,
    /** @brief Occupancy has reached the filling-up threshold. */
    FillingUp = 2,
    /** @brief Occupancy has reached the likely-full threshold. */
    LikelyFull = 3
};

/**
 * @brief Classifies facility occupancy using the existing display thresholds.
 * @owner This is the single owner of facility occupancy thresholds and classification.
 */
class FacilityOccupancyPolicy final {
public:
    /** @brief First occupancy percentage classified as filling up. */
    static constexpr double kFillingUpFromPercent = 50.0;

    /** @brief First occupancy percentage classified as likely full. */
    static constexpr double kLikelyFullFromPercent = 80.0;

    /**
     * @brief Classifies one reported facility occupancy value.
     * @param spacesAvailable The reported number of available spaces.
     * @param capacity The reported facility capacity.
     * @param recentReport Whether the report passed freshness validation.
     * @return The existing occupancy level, from 0 (unknown) through 3.
     * @note Percentages use the existing 0 to 100 scale.
     * @policy Thresholds are 50% and 80%; boundaries retain the existing comparisons.
     */
    [[nodiscard]] static FacilityOccupancyLevel levelFor(
        int spacesAvailable,
        int capacity,
        bool recentReport) noexcept
    {
        if (!recentReport || capacity <= 0)
            return FacilityOccupancyLevel::Unknown;

        const double occupancy = 100.0
                                 * (static_cast<double>(capacity) - spacesAvailable)
                                 / capacity;
        if (occupancy < kFillingUpFromPercent)
            return FacilityOccupancyLevel::LikelyFree;
        if (occupancy < kLikelyFullFromPercent)
            return FacilityOccupancyLevel::FillingUp;
        return FacilityOccupancyLevel::LikelyFull;
    }
};

}  // namespace parkere::common
