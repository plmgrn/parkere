/**
 * @file facility_freshness_policy.hpp
 * @brief Defines the shared facility-report freshness policy.
 */

#pragma once

#include <chrono>

namespace parkere::common {

/**
 * @brief Defines which facility-report timestamp ages are considered recent.
 * @owner This is the single owner of facility-report freshness limits.
 */
class FacilityFreshnessPolicy final {
public:
    /** @brief Maximum tolerated age into the future. */
    static constexpr std::chrono::milliseconds kFutureTolerance{
        std::chrono::minutes{5}};

    /** @brief Maximum tolerated age in the past. */
    static constexpr std::chrono::milliseconds kMaximumAge{
        std::chrono::minutes{15}};

    /**
     * @brief Checks whether a report age is within the existing freshness limits.
     * @param ageMilliseconds Report age in milliseconds; negative values are future timestamps.
     * @return True when the age is inclusively between -5 and 15 minutes.
     * @policy Both boundaries are inclusive, matching the existing View checks.
     */
    [[nodiscard]] static bool isRecent(double ageMilliseconds) noexcept
    {
        return ageMilliseconds >= -kFutureTolerance.count()
               && ageMilliseconds <= kMaximumAge.count();
    }
};

}  // namespace parkere::common
