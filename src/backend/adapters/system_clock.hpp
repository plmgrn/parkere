#pragma once

#include <chrono>

#include "backend/ports/i_clock.hpp"

namespace parkere::backend {

/** IClock implementation backed by the operating system wall clock. */
class SystemClock final : public IClock {
public:
    /** @return the current time truncated to whole seconds */
    TimePoint now() const override {
        return std::chrono::time_point_cast<std::chrono::seconds>(std::chrono::system_clock::now());
    }
};

} // namespace parkere::backend
