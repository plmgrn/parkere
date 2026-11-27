#pragma once

/**
 * @file units.hpp
 * @brief Defines small wrappers that distinguish common physical quantities.
 */

namespace parkere::common {

/**
 * @brief Represents a vehicle count.
 * @note The stored numeric value is measured in vehicles.
 * @owner This is the shared vehicle-count unit type.
 */
struct Vehicles {
    /**
     * @brief Creates a vehicle count from its numeric value.
     * @param value The count in vehicles.
     */
    explicit constexpr Vehicles(double value) : value_(value) {}

    /** @brief Gets the vehicle count. @return The count in vehicles. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};


/**
 * @brief Represents a traffic rate.
 * @note The stored numeric value is measured in vehicles per hour.
 * @owner This is the shared vehicles-per-hour unit type.
 */
struct RateVehPerHour {
    /**
     * @brief Creates a rate from its numeric value.
     * @param value The rate in vehicles per hour.
     */
    explicit constexpr RateVehPerHour(double value) : value_(value) {}

    /** @brief Gets the traffic rate. @return The rate in vehicles per hour. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};


/**
 * @brief Represents a distance.
 * @note The stored numeric value is measured in meters.
 * @owner This is the shared meter unit type.
 */
struct Meters {
    /**
     * @brief Creates a distance from its numeric value.
     * @param value The distance in meters.
     */
    explicit constexpr Meters(double value) : value_(value) {}

    /** @brief Gets the distance. @return The distance in meters. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};


/**
 * @brief Represents an angle.
 * @note The stored numeric value is measured in degrees.
 * @owner This is the shared degree unit type.
 */
struct Degrees {
    /**
     * @brief Creates an angle from its numeric value.
     * @param value The angle in degrees.
     */
    explicit constexpr Degrees(double value) : value_(value) {}

    /** @brief Gets the angle. @return The angle in degrees. */
    [[nodiscard]] constexpr double value() const {
        return value_;
    }

private:
    double value_;
};

}  // namespace parkere::common
