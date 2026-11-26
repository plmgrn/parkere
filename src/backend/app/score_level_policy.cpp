/**
 * @file score_level_policy.cpp
 * @brief Implements backend occupancy score classification.
 */

#include "backend/app/score_level_policy.hpp"

#include <cmath>
#include <stdexcept>

namespace parkere::backend {

/**
 * @brief Creates a policy with validated thresholds.
 * @param thresholds The score boundaries for the occupancy levels.
 * @throws std::invalid_argument If the thresholds are invalid.
 */
ScoreLevelPolicy::ScoreLevelPolicy(LevelThresholds thresholds)
    : thresholds_(thresholds) {
    if (!std::isfinite(thresholds_.mediumFrom)
        || !std::isfinite(thresholds_.highFrom)
        || !std::isfinite(thresholds_.fullFrom)
        || thresholds_.mediumFrom <= 0.0
        || thresholds_.mediumFrom >= thresholds_.highFrom
        || thresholds_.highFrom >= thresholds_.fullFrom
        || thresholds_.fullFrom > 100.0) {
        throw std::invalid_argument("occupancy level thresholds must satisfy "
                                    "0 < mediumFrom < highFrom < fullFrom <= 100");
    }
}

/**
 * @brief Classifies an occupancy score.
 * @param score Score in the expected range 0 to 100, or empty if unavailable.
 * @return Unknown for an empty or non-finite score; otherwise its configured level.
 */
OccupancyLevel ScoreLevelPolicy::levelFor(std::optional<double> score) const {
    if (!score || !std::isfinite(*score))
        return OccupancyLevel::Unknown;

    // Check the highest boundary first so each score maps to exactly one level.
    if (*score >= thresholds_.fullFrom)
        return OccupancyLevel::Full;
    if (*score >= thresholds_.highFrom)
        return OccupancyLevel::High;
    if (*score >= thresholds_.mediumFrom)
        return OccupancyLevel::Medium;
    return OccupancyLevel::Low;
}

} // namespace parkere::backend
