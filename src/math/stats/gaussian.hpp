/**
 * @file gaussian.hpp
 * @brief Declares Gaussian estimates and arithmetic operations.
 */

#pragma once

#include <span>

namespace parkere::math::stats {

/**
 * @brief Represents a normally distributed estimate with a mean and variance.
 * @unverified Construction does not enforce finite means or nonnegative finite variances.
 */
struct Gaussian {
    double mean;
    double variance;

    /**
     * @brief Adds independent Gaussian quantities.
     * @param other The independent quantity to add.
     * @return The sum with variances added.
     * @assumption The inputs are independent.
     */
    [[nodiscard]] Gaussian add(const Gaussian& other) const;

    /**
     * @brief Subtracts an independent Gaussian quantity.
     * @param other The independent quantity to subtract.
     * @return The difference with variances added.
     * @assumption The inputs are independent.
     */
    [[nodiscard]] Gaussian subtract(const Gaussian& other) const;

    /**
     * @brief Scales the mean by k and the variance by k squared.
     * @param k The scale factor.
     * @return The scaled Gaussian.
     */
    [[nodiscard]] Gaussian scale(double k) const;
};

/**
 * @brief Adds independent Gaussian quantities from a span.
 * @param values The Gaussian values to add.
 * @return The sum, or a zero Gaussian for an empty span.
 * @assumption All inputs are independent.
 */
[[nodiscard]] Gaussian sum(std::span<const Gaussian> values);

}  // namespace parkere::math::stats
