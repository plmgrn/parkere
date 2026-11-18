#pragma once

#include <cmath>
#include <gtest/gtest.h>

/** Compares floating-point values using absolute plus relative tolerance. */
inline void expectNear(
    double actual,
    double expected,
    double relTol,
    double absTol) {
    EXPECT_NEAR(actual, expected, absTol + relTol * std::abs(expected));
}
