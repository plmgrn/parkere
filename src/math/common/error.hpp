#pragma once

#include <string>

namespace parkere::math::common {

/** Describes a failure returned by a math-library operation. */
struct Error {
    /** Identifies the kind of failure. */
    enum class Code {
        NotImplemented,
        InvalidArgument,
        MissingData
    };

    Code code;
    std::string message;
};

}  // namespace parkere::math::common
