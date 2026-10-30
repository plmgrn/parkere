#pragma once

#include <span>

namespace parkere::math::stats {

/** Represents a normally distributed estimate with a mean and variance. */
struct Gaussian {
    double mean;
    double variance;

    /**
     * Adds independent Gaussian quantities.
     * @param other The independent quantity to add.
     * @return The sum with variances added.
     */
    [[nodiscard]] Gaussian add(const Gaussian& other) const;

    /**
     * Subtracts an independent Gaussian quantity.
     * @param other The independent quantity to subtract.
     * @return The difference with variances added.
     */
    [[nodiscard]] Gaussian subtract(const Gaussian& other) const;

    /**
     * Scales the mean by k and the variance by k squared.
     * @param k The scale factor.
     * @return The scaled Gaussian.
     */
    [[nodiscard]] Gaussian scale(double k) const;
};

/**
 * Adds independent Gaussian quantities from a span.
 * @param values The Gaussian values to add.
 * @return The sum, or a zero Gaussian for an empty span.
 */
[[nodiscard]] Gaussian sum(std::span<const Gaussian> values);

}  // namespace parkere::math::stats
