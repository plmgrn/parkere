#pragma once

/**
 * @file result.hpp
 * @brief Provides backend names for the shared error and result types.
 */

#include "common/result.hpp"

namespace parkere::backend {

/** @brief Backend alias for the shared error value. */
using Error = ::parkere::math::common::Error;

/**
 * @brief Backend alias for the shared result type.
 * @tparam T Type of the successful value.
 */
template <class T>
using Result = ::parkere::math::common::Result<T>;

}  // namespace parkere::backend
