#pragma once

#include <optional>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/** @brief Backend-side occupancy classes. ParkereAPI maps these to the UI's level type. */
enum class OccupancyLevel { Unknown, Low, Medium, High, Full };

/** @brief Score thresholds (0..100) separating the levels.
 * Final policy agreed with the app semantics:
 * 0-39   LikelyFree/Low
 * 40-69  FillingUp/Medium
 * 70-91  LikelyFull/High
 * 92-100 Full
 */
struct LevelThresholds {
    double mediumFrom{40.0};
    double highFrom{70.0};
    double fullFrom{92.0};
};

/**
 * @brief Single place that turns a 0..100 score into a level.
 */
class ScoreLevelPolicy {
public:
    explicit ScoreLevelPolicy(LevelThresholds thresholds = {});

    /** @return Unknown for an empty score, otherwise the level the score falls into. */
    OccupancyLevel levelFor(std::optional<double> score) const;

private:
    LevelThresholds thresholds_;
};

} // namespace parkere::backend
