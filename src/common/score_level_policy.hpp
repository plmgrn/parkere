/**
 * @file score_level_policy.hpp
 * @brief Defines the shared score thresholds and level classification policy.
 */

#pragma once

#include <cmath>
#include <optional>
#include <stdexcept>

namespace parkere::common {

/**
 * @brief Backend score categories produced by the shared policy.
 * @owner This is the single definition of the shared policy's result categories.
 */
enum class ScoreLevel {
    /** @brief Score is unavailable or invalid. */
    Unknown,
    /** @brief Score is below the medium boundary. */
    Low,
    /** @brief Score is at or above the medium boundary. */
    Medium,
    /** @brief Score is at or above the high boundary. */
    High,
    /** @brief Score is at or above the full boundary. */
    Full
};

/**
 * @brief Score boundaries used to classify occupancy estimates.
 * @note Values use the 0 to 100 score scale.
 * @owner This is the single definition of the default score boundaries.
 */
struct ScoreLevelThresholds {
    /** @brief Lowest score classified as Medium. */
    double mediumFrom{40.0};
    /** @brief Lowest score classified as High. */
    double highFrom{70.0};
    /** @brief Lowest score classified as Full. */
    double fullFrom{92.0};
};

/**
 * @brief Classifies occupancy scores using shared threshold values.
 * @owner This is the single implementation of score-to-level classification.
 * @policy Boundaries are inclusive on the lower edge.
 */
class ScoreLevelPolicy {
public:
    /**
     * @brief Creates a policy with validated thresholds.
     * @param thresholds The score boundaries for the occupancy levels.
     * @throws std::invalid_argument If the thresholds are non-finite, out of range,
     *         or not strictly increasing.
     */
    explicit ScoreLevelPolicy(ScoreLevelThresholds thresholds = {})
        : thresholds_(thresholds)
    {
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
    [[nodiscard]] ScoreLevel levelFor(std::optional<double> score) const
    {
        if (!score || !std::isfinite(*score))
            return ScoreLevel::Unknown;

        //check the highest boundary first so each score maps to exactly one level
        if (*score >= thresholds_.fullFrom)
            return ScoreLevel::Full;
        if (*score >= thresholds_.highFrom)
            return ScoreLevel::High;
        if (*score >= thresholds_.mediumFrom)
            return ScoreLevel::Medium;
        return ScoreLevel::Low;
    }

private:
    ScoreLevelThresholds thresholds_;
};

}  // namespace parkere::common
