/**
 * @file logger.hpp
 * @brief Declares the application logging interface.
 */

#pragma once

#include <string_view>

namespace parkere::common {

/**
 * @brief Severity for an application log message.
 */
enum class LogLevel {
    /** @brief Informational message. */
    Info,
    /** @brief Recoverable or ignored condition. */
    Warning,
    /** @brief Operation or callback failure. */
    Error
};

/**
 * @brief Receives application log messages from injected components.
 * @owner This is the single application logging contract.
 * @note Implementations must support calls from multiple application threads.
 */
class ILogger {
public:
    /**
     * @brief Destroys the logger interface.
     */
    virtual ~ILogger() = default;

    /**
     * @brief Writes a message at the given severity.
     * @param level The message severity.
     * @param message The message text, valid for the duration of this call.
     * @return Nothing.
     */
    virtual void log(LogLevel level, std::string_view message) = 0;
};

}  // namespace parkere::common
