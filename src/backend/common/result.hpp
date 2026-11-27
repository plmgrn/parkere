#pragma once

/**
 * @file result.hpp
 * @brief Provides backend names for the shared error and result types.
 */

#include "common/result.hpp"

namespace parkere::backend {

/**
 * @brief Backend alias for the shared error value.
 * @policy Forwards to parkere::common::Error without defining a second error type.
 */
using Error = ::parkere::common::Error;

/**
 * @brief Backend alias for the shared result type.
 * @tparam T Type of the successful value.
 * @policy Forwards to parkere::common::Result without defining a second result type.
 */
template <class T>
using Result = ::parkere::common::Result<T>;

}  // namespace parkere::backend
