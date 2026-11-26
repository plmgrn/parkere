#pragma once

/**
 * @file system_clock.hpp
 * @brief Declares the system-wall-clock adapter.
 */

#include <chrono>

#include "backend/ports/i_clock.hpp"

namespace parkere::backend {

/** @brief IClock implementation backed by the operating system wall clock. */
class SystemClock final : public IClock {
public:
    /**
     * @brief Gets current system time at whole-second resolution.
     * @return Current system time truncated to whole seconds.
     */
    [[nodiscard]] TimePoint now() const override {
        return std::chrono::time_point_cast<std::chrono::seconds>(std::chrono::system_clock::now());
    }
};

} // namespace parkere::backend
