/**
 * @file data_quality.hpp
 * @brief Declares the math namespace alias for traffic quality statuses.
 */

#pragma once

#include "../../domain/traffic/data_quality.hpp"

namespace parkere::math::traffic {

/**
 * @brief Math namespace alias for the domain traffic quality type.
 * @owner The definition is in domain/traffic/data_quality.hpp.
 */
using DataQuality = ::parkere::traffic::DataQuality;

}  // namespace parkere::math::traffic
