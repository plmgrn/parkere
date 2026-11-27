/**
 * @file parking_ids.hpp
 * @brief Defines distinct identifiers for parking areas and facilities.
 */

#pragma once

#include <compare>
#include <string>
#include <utility>

namespace parkere::parking {

/**
 * @brief Identifies a parking area across domain, math, and backend values.
 * @owner This type owns the canonical parking-area identifier representation.
 */
class ParkingAreaId {
public:
    /**
     * @brief Creates an empty identifier.
     */
    ParkingAreaId() = default;

    /**
     * @brief Creates an identifier from its external string representation.
     * @param value The identifier text.
     */
    explicit ParkingAreaId(std::string value)
        : value_(std::move(value))
    {
    }

    /**
     * @brief Gets the external string representation.
     * @return A reference to the identifier text.
     * @note The reference remains valid while this identifier is not modified.
     */
    [[nodiscard]] const std::string& value() const noexcept
    {
        return value_;
    }

    /**
     * @brief Compares two parking-area identifiers for equality.
     * @param lhs The first identifier.
     * @param rhs The second identifier.
     * @return True when both identifiers contain the same text.
     */
    friend bool operator==(const ParkingAreaId& lhs, const ParkingAreaId& rhs) = default;

    /**
     * @brief Orders parking-area identifiers by their stored text.
     * @param lhs The first identifier.
     * @param rhs The second identifier.
     * @return The lexicographic comparison result.
     */
    friend auto operator<=>(const ParkingAreaId& lhs, const ParkingAreaId& rhs) = default;

private:
    std::string value_;
};

/**
 * @brief Identifies a parking facility independently of parking-area identifiers.
 * @owner This type owns the canonical parking-facility identifier representation.
 */
class ParkingFacilityId {
public:
    /**
     * @brief Creates an empty identifier.
     */
    ParkingFacilityId() = default;

    /**
     * @brief Creates an identifier from its external string representation.
     * @param value The identifier text.
     */
    explicit ParkingFacilityId(std::string value)
        : value_(std::move(value))
    {
    }

    /**
     * @brief Gets the external string representation.
     * @return A reference to the identifier text.
     * @note The reference remains valid while this identifier is not modified.
     */
    [[nodiscard]] const std::string& value() const noexcept
    {
        return value_;
    }

    /**
     * @brief Compares two parking-facility identifiers for equality.
     * @param lhs The first identifier.
     * @param rhs The second identifier.
     * @return True when both identifiers contain the same text.
     */
    friend bool operator==(const ParkingFacilityId& lhs, const ParkingFacilityId& rhs) = default;

    /**
     * @brief Orders parking-facility identifiers by their stored text.
     * @param lhs The first identifier.
     * @param rhs The second identifier.
     * @return The lexicographic comparison result.
     */
    friend auto operator<=>(const ParkingFacilityId& lhs, const ParkingFacilityId& rhs) = default;

private:
    std::string value_;
};

}  // namespace parkere::parking
