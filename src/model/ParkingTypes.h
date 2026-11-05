#pragma once

// Data types shared between the UI and the backend (ParkereAPI).
// Kept free of Qt so that the backend can use them without depending on Qt.
// Status: planned, the final fields are still to be agreed with the backend.

#include <chrono>
#include <optional>
#include <string>
#include <vector>

using TimePoint = std::chrono::system_clock::time_point;

// A geographic position, always in WGS84 (EPSG:4326) degrees.
// The source data is in EPSG:3878; the backend converts it before returning.
struct Coordinate {
    double latitude = 0.0;
    double longitude = 0.0;
};

enum class PaymentType {
    Paid,
    ParkingDisc
};

struct ParkingArea {
    std::string id;
    std::string name;
    std::string zone;                  // Payment zone
    PaymentType paymentType = PaymentType::Paid;
    std::optional<int> capacity;       // Number of spaces, if known
    std::vector<Coordinate> polygon;
    Coordinate center;
};

struct TrafficStation {
    std::string id;
    std::string name;
    Coordinate position;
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
    TimePoint time;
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
};
