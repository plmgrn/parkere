/**
 * @file data_quality.hpp
 * @brief Defines shared quality statuses for traffic observations.
 */

#pragma once

namespace parkere::traffic {

/**
 * @brief Describes the quality status of a traffic measurement.
 * @owner The domain owns the shared traffic measurement quality values.
 */
enum class DataQuality {
    /** @brief The source measurement is usable without imputation. */
    Ok,
    /** @brief The value was carried forward from an earlier measurement. */
    Imputed,
    /** @brief The source measurement is not usable as an authoritative value. */
    Faulty,
};

}  // namespace parkere::traffic
