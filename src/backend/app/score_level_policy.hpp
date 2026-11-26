#pragma once

/**
 * @file score_level_policy.hpp
 * @brief Declares score thresholds and backend occupancy classification.
 */

#include <optional>

namespace parkere::backend {

/**
 * @brief Backend-side occupancy classes.
 * @note ParkereAPI maps these categories to the UI's level type.
 */
enum class OccupancyLevel { Unknown, Low, Medium, High, Full };

/**
 * @brief Score thresholds separating the occupancy levels.
 * @note Thresholds must be finite and satisfy 0 < mediumFrom < highFrom
 * < fullFrom <= 100.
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
    /**
     * @brief Creates a policy with validated thresholds.
     * @param thresholds The score boundaries for the occupancy levels.
     * @throws std::invalid_argument If the thresholds are non-finite, out of range,
     *         or not strictly increasing.
     */
    explicit ScoreLevelPolicy(LevelThresholds thresholds = {});

    /**
     * @brief Classifies an occupancy score.
     * @param score Score in the expected range 0 to 100, or empty if unavailable.
     * @return Unknown for an empty or non-finite score; otherwise its configured level.
     */
    [[nodiscard]] OccupancyLevel levelFor(std::optional<double> score) const;

private:
    LevelThresholds thresholds_;
};

} // namespace parkere::backend
