#pragma once

#include "domain/parking/parking_polygon.hpp"

// Data types shared between the UI and the backend (ParkereAPI).
// Kept free of Qt so that the backend can use them without depending on Qt.
// Status: planned, the final fields are still to be agreed with the backend.

#include <chrono>
#include <optional>
#include <string>
#include <vector>

using TimePoint = std::chrono::system_clock::time_point;

enum class PaymentType {
    Paid = 0,
    ParkingDisc = 1,
    Free = 2,
    Unknown = 3
};

struct ParkingArea {
    std::string name;
    std::string zone;                  // Payment zone
    PaymentType paymentType = PaymentType::Unknown;
    // Shared by the UI and math library; owns identity, capacity and geometry.
    parkere::parking::ParkingPolygon polygon;
};

struct TrafficStation {
    std::string id;
    std::string name;
    parkere::geo::GeoPoint position;
    int volume = 0;                    // Vehicles per hour
};

enum class OccupancyLevel {
    Unknown,
    LikelyFree,
    FillingUp,
    LikelyFull
};

struct OccupancyEstimate {
    std::string areaId;
    int score = 0;                     // 0-100
    OccupancyLevel level = OccupancyLevel::Unknown;
    TimePoint time;                    // Requested estimate time
    std::optional<TimePoint> sourceTime; // Data-bin end used for this estimate, if known
    std::optional<double> confidence;  // 0-1; unset when confidence is unavailable
};

struct HourlyProfilePoint {
    int hour = 0;                      // 0-23, local time
    int occupancyScore = 0;            // 0-100
    int trafficVolume = 0;             // Vehicles per hour
    double precipitation = 0.0;        // mm per hour
};

// Hourly occupancy, traffic and precipitation of one area over one day.
struct DailyProfile {
    std::string areaId;
    std::vector<HourlyProfilePoint> hours;
};

struct DataStatus {
    bool ok = false;
    std::string message;
    bool parkingDataUpdated = false; // Area update succeeded despite an optional-source failure.
};
