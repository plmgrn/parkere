#pragma once

/**
 * @file result.hpp
 * @brief Defines success-or-error result types shared by library components.
 */

#include "common/error.hpp"

#include <optional>
#include <utility>
#include <variant>

namespace parkere::common {

/**
 * @brief Holds either a successful value or an Error.
 * @tparam T Type of the successful value.
 * @owner This is the canonical shared success-or-error result type.
 */
template <typename T>
class Result {
public:
    /**
     * @brief Creates a successful result from a value.
     * @param value The value to store.
     */
    Result(T value) : data_(std::move(value)) {}

    /**
     * @brief Creates a failed result from an error.
     * @param error The failure to store.
     */
    Result(Error error) : data_(std::move(error)) {}

    /** @brief Checks whether the result contains a value. @return True on success. */
    [[nodiscard]] bool ok() const noexcept {
        return std::holds_alternative<T>(data_);
    }

    /** @brief Gets the successful value. @return A pointer to the value, or nullptr on failure. */
    [[nodiscard]] const T* value() const noexcept {
        return std::get_if<T>(&data_);
    }

    /** @brief Gets the failure. @return A pointer to the error, or nullptr on success. */
    [[nodiscard]] const Error* error() const noexcept {
        return std::get_if<Error>(&data_);
    }

private:
    std::variant<T, Error> data_;
};


/**
 * @brief Holds success or an Error for an operation without a value.
 * @owner This specialization is the canonical shared no-value result type.
 */
template <>
class Result<void> {
public:
    /** @brief Creates a successful result. */
    Result() = default;

    /**
     * @brief Creates a failed result from an error.
     * @param error The failure to store.
     */
    Result(Error error) : error_(std::move(error)) {}

    /** @brief Checks whether the result represents success. @return True on success. */
    [[nodiscard]] bool ok() const noexcept {
        return !error_.has_value();
    }

    /**
     * @brief Completes successful access.
     * @note Call only after checking @c ok().
     */
    void value() const noexcept {}

    /** @brief Gets the failure. @return A pointer to the error, or nullptr on success. */
    [[nodiscard]] const Error* error() const noexcept {
        return error_ ? &*error_ : nullptr;
    }

private:
    std::optional<Error> error_;
};

}  // namespace parkere::common
