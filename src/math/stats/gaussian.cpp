#include "stats/gaussian.hpp"

namespace parkere::math::stats {

Gaussian Gaussian::add(const Gaussian& other) const {
    return {mean + other.mean, variance + other.variance};
}

Gaussian Gaussian::subtract(const Gaussian& other) const {
    return {mean - other.mean, variance + other.variance};
}

Gaussian Gaussian::scale(double k) const {
    return {mean * k, variance * k * k};
}

Gaussian sum(std::span<const Gaussian> values) {
    Gaussian total{0.0, 0.0};
    for (const Gaussian& value : values) {
        total = total.add(value);
    }
    return total;
}

}  // namespace parkere::math::stats
