#pragma once

namespace parkere::math::common {

/** Represents a vehicle count. */
struct Vehicles {
    /**
     * Creates a vehicle count from its numeric value.
     * @param value The count in vehicles.
     */
    explicit constexpr Vehicles(double value) : value_(value) {}

    /** @return The count in vehicles. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};

/** Represents a rate in vehicles per hour. */
struct RateVehPerHour {
    /**
     * Creates a rate from its numeric value.
     * @param value The rate in vehicles per hour.
     */
    explicit constexpr RateVehPerHour(double value) : value_(value) {}

    /** @return The rate in vehicles per hour. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};

/** Represents a distance in meters. */
struct Meters {
    /**
     * Creates a distance from its numeric value.
     * @param value The distance in meters.
     */
    explicit constexpr Meters(double value) : value_(value) {}

    /** @return The distance in meters. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};

/** Represents an angle in degrees. */
struct Degrees {
    /**
     * Creates an angle from its numeric value.
     * @param value The angle in degrees.
     */
    explicit constexpr Degrees(double value) : value_(value) {}

    /** @return The angle in degrees. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};

}  // namespace parkere::math::common
