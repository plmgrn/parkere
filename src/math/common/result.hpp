#pragma once

#include "common/error.hpp"

#include <optional>
#include <utility>
#include <variant>

namespace parkere::math::common {

/** Holds either a successful value or an Error without throwing across interfaces. */
template <typename T>
class Result {
public:
    /**
     * Creates a successful result from a value.
     * @param value The value to store.
     */
    Result(T value) : data_(std::move(value)) {}

    /**
     * Creates a failed result from an error.
     * @param error The failure to store.
     */
    Result(Error error) : data_(std::move(error)) {}

    /** @return True when the result contains a value. */
    [[nodiscard]] bool ok() const noexcept {
        return std::holds_alternative<T>(data_);
    }

    /** @return A pointer to the value, or nullptr when the result contains an error. */
    [[nodiscard]] const T* value() const noexcept {
        return std::get_if<T>(&data_);
    }

    /** @return A pointer to the error, or nullptr when the result contains a value. */
    [[nodiscard]] const Error* error() const noexcept {
        return std::get_if<Error>(&data_);
    }

private:
    std::variant<T, Error> data_;
};

/** Holds success or an Error for operations that do not return a value. */
template <>
class Result<void> {
public:
    /** Creates a successful result. */
    Result() = default;

    /**
     * Creates a failed result from an error.
     * @param error The failure to store.
     */
    Result(Error error) : error_(std::move(error)) {}

    /** @return True when the result represents success. */
    [[nodiscard]] bool ok() const noexcept {
        return !error_.has_value();
    }

    /** Completes successful access after the caller has checked ok(). */
    void value() const noexcept {}

    /** @return A pointer to the error, or nullptr on success. */
    [[nodiscard]] const Error* error() const noexcept {
        return error_ ? &*error_ : nullptr;
    }

private:
    std::optional<Error> error_;
};

}  // namespace parkere::math::common
