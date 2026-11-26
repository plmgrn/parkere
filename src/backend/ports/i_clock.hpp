#pragma once

/**
 * @file i_clock.hpp
 * @brief Declares the backend clock interface.
 */

#include "backend/common/time_types.hpp"

namespace parkere::backend {

/**
 * @brief Source of the current time.
 *
 * Exists so the service never calls the system clock directly,
 * which keeps bin selection deterministic and replayable.
 */
class IClock {
public:
    IClock() = default;
    IClock(const IClock&) = default;
    IClock& operator=(const IClock&) = default;
    IClock(IClock&&) = default;
    IClock& operator=(IClock&&) = default;

    /** @brief Destroys the clock interface. */
    virtual ~IClock() = default;

    /** @brief Gets the current time. @return Current time with second resolution. */
    [[nodiscard]] virtual TimePoint now() const = 0;
};

} // namespace parkere::backend
