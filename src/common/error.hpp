#pragma once

/**
 * @file error.hpp
 * @brief Defines the common error value returned by library operations.
 */

#include <string>

namespace parkere::math::common {

/** @brief Describes a failure returned by a library operation. */
struct Error {

    /** @brief Classifies the failure. */
    enum class Code {
        /** @brief The requested operation is not implemented. */
        NotImplemented,
        /** @brief An input argument is invalid. */
        InvalidArgument,
        /** @brief Required data is unavailable. */
        MissingData
    };

    /** @brief Category of the failure. */
    Code code;
    
    /** @brief Human-readable description of the failure. */
    std::string message;
};

}  // namespace parkere::math::common
