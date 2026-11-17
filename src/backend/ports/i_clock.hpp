#pragma once

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Source of the current time.
 *
 * Exists so the service never calls the system clock directly,
 * which keeps bin selection deterministic and replayable.
 */
class IClock {
public:
    virtual ~IClock() = default;

    /** @return current UTC time with second resolution. */
    virtual TimePoint now() const = 0;
};

} // namespace parkere::backend
