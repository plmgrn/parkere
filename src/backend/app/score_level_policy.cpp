#include "backend/app/score_level_policy.hpp"

#include <cmath>

namespace parkere::backend {

ScoreLevelPolicy::ScoreLevelPolicy(LevelThresholds thresholds)
    : thresholds_(thresholds) {}

/** @return Unknown for absent or non-finite scores, otherwise the configured level. */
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
