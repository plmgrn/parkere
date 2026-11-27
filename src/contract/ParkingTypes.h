#pragma once

/**
 * @file ParkingTypes.h
 * @brief Defines Qt-free data types shared by the UI and backend contract.
 */

#include "domain/parking/parking_area_data.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

/**
 * @brief Represents a system-clock time point.
 * @owner This is the contract's native-precision system-clock time-point alias.
 * @note The backend uses its separate second-resolution alias in backend/common/time_types.hpp.
 */
using TimePoint = std::chrono::system_clock::time_point;

/** @brief Contract name for the domain parking-area identifier. */
using ParkingAreaId = parkere::parking::ParkingAreaId;

/**
 * @brief Payment methods and states for a parking area.
 */
enum class PaymentType {
    Paid = 0,
    ParkingDisc = 1,
    Free = 2,
    Unknown = 3
};

/**
 * @brief Parking-area metadata and geometry.
 */
struct ParkingArea {
    std::string zone;                  // Payment zone
    PaymentType paymentType = PaymentType::Unknown;
    parkere::parking::ParkingAreaData data;
};

/**
 * @brief A traffic measurement station and its traffic volume.
 * @note Volume is measured in vehicles per hour.
 */
struct TrafficStation {
    std::string id;
    std::string name;
    parkere::geo::GeoPoint position;
    int volume = 0;                    // Vehicles per hour
};

/**
 * @brief Coarse occupancy categories for an area.
 */
enum class OccupancyLevel {
    Unknown,
    LikelyFree,
    FillingUp,
    LikelyFull
};

/**
 * @brief An occupancy score and its source timing and confidence.
 * @note Score is in the range 0 to 100; confidence, when present, is 0 to 1.
 */
struct OccupancyEstimate {
    /** @policy Refers to the canonical identifier defined by ParkingAreaId. */
    ParkingAreaId areaId;
    int score = 0;                     // 0-100
    OccupancyLevel level = OccupancyLevel::Unknown;
    TimePoint time;                    // Requested estimate time
    std::optional<TimePoint> sourceTime; // Data-bin end used for this estimate, if known
    std::optional<double> confidence;  // 0-1; unset when confidence is unavailable
};

/**
 * @brief One hour of occupancy, traffic, and precipitation data.
 * @note Hour is local time from 0 to 23; precipitation is in millimeters/hour.
 */
struct HourlyProfilePoint {
    int hour = 0;                      // 0-23, local time
    int occupancyScore = 0;            // 0-100
    int trafficVolume = 0;             // Vehicles per hour
    double precipitation = 0.0;        // mm per hour
};

/**
 * @brief Hourly occupancy, traffic, and precipitation for one area and day.
 */
struct DailyProfile {
    /** @policy Refers to the canonical identifier defined by ParkingAreaId. */
    ParkingAreaId areaId;
    std::vector<HourlyProfilePoint> hours;
};

/**
 * @brief Reports whether a data update succeeded and what sources updated.
 */
struct DataStatus {
    bool ok = false;
    std::string message;
    bool parkingDataUpdated = false; // Area update succeeded despite an optional-source failure.
};
