/**
 * @file score_level_policy.hpp
 * @brief Provides backend names for the common score-level policy.
 */

#pragma once

#include "../../common/score_level_policy.hpp"

namespace parkere::backend {

/**
 * @brief Backend compatibility name for a common score category.
 * @note The category definition is owned by `parkere::common::ScoreLevel`.
 */
using OccupancyLevel = ::parkere::common::ScoreLevel;

/**
 * @brief Backend compatibility name for the common score thresholds.
 * @note The threshold definition is owned by `parkere::common::ScoreLevelThresholds`.
 */
using LevelThresholds = ::parkere::common::ScoreLevelThresholds;

/**
 * @brief Backend compatibility name for the common score policy.
 * @note The policy definition is owned by `parkere::common::ScoreLevelPolicy`.
 */
using ScoreLevelPolicy = ::parkere::common::ScoreLevelPolicy;

} // namespace parkere::backend
