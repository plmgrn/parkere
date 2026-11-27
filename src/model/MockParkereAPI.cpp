/**
 * @file MockParkereAPI.cpp
 * @brief Implements deterministic mock parking, traffic, and estimate data.
 */

#include "MockParkereAPI.h"

#include "common/score_level_policy.hpp"
#include "common/time_utils.hpp"

#include <QTimer>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <ctime>

namespace {

/**
 * @brief Configures one mock parking area.
 */
struct AreaSpec {
    const char* id;
    const char* name;
    const char* zone;
    PaymentType paymentType;
    std::optional<int> capacity;
    double latitude;       // Center of the area
    double longitude;
    double halfHeight;     // Half of the size in degrees of latitude
    double halfWidth;      // Half of the size in degrees of longitude
    int offset;
    bool hasEstimate;
};

// Rough locations of parking areas in Tampere city centre.
const auto kAreas = std::to_array<AreaSpec>({
    {"hameenkatu", "Hämeenkatu", "Zone 1", PaymentType::Paid, 60,
     61.4983, 23.7655, 0.00018, 0.0022, 15, true},
    {"kauppahalli", "Kauppahalli", "Zone 1", PaymentType::Paid, 45,
     61.4963, 23.7585, 0.00030, 0.0009, 12, true},
    {"koskipuisto", "Koskipuisto", "Zone 1", PaymentType::Paid, 35,
     61.4953, 23.7655, 0.00025, 0.0010, 5, true},
    {"laukontori", "Laukontori", "Zone 1", PaymentType::Paid, 80,
     61.4937, 23.7608, 0.00030, 0.0012, 0, true},
    {"tuomiokirkonkatu", "Tuomiokirkonkatu", "Zone 2", PaymentType::Paid, 50,
     61.5003, 23.7722, 0.00060, 0.0006, -10, true},
    {"ratina", "Ratina", "Zone 2", PaymentType::ParkingDisc, std::nullopt,
     61.4918, 23.7668, 0.00040, 0.0014, -18, true},
    {"pyynikintori", "Pyynikintori", "Zone 3", PaymentType::Paid, 70,
     61.4973, 23.7445, 0.00040, 0.0011, -30, true},
    // No estimate, so that the Unknown level can be tested
    {"nasilinna", "Näsilinna", "Zone 3", PaymentType::ParkingDisc, 25,
     61.5052, 23.7570, 0.00030, 0.0010, -20, false},
});

/**
 * @brief Configures one mock traffic station.
 */
struct StationSpec {
    const char* id;
    const char* name;
    double latitude;
    double longitude;
    double scale;          // Relative traffic volume of the station
};

// Traffic measurement stations on the main roads leading to the centre.
const auto kStations = std::to_array<StationSpec>({
    {"tms-hatanpaa", "Hatanpään valtatie", 61.4875, 23.7705, 1.2},
    {"tms-paasikiventie", "Paasikiventie", 61.5065, 23.7480, 1.0},
    {"tms-teiskontie", "Teiskontie", 61.5005, 23.7920, 0.9},
    {"tms-pispala", "Pispalan valtatie", 61.5020, 23.7310, 0.8},
});

// Typical demand by hour: weekdays are busy during working hours,
// Saturdays in the afternoon and Sundays are quiet.
const std::array<int, 24> kWeekdayProfile = {15, 12, 10, 10, 10, 15, 25, 45, 62, 70, 74, 76,
                                             76, 75, 72, 70, 66, 60, 52, 45, 38, 30, 24, 18};
const std::array<int, 24> kSaturdayProfile = {22, 18, 15, 12, 10, 10, 12, 18, 28, 40, 52, 64,
                                              72, 76, 76, 72, 64, 55, 48, 44, 40, 36, 32, 26};
const std::array<int, 24> kSundayProfile = {22, 18, 15, 12, 10, 10, 10, 12, 18, 26, 36, 44,
                                            48, 50, 50, 46, 40, 34, 30, 26, 22, 18, 15, 12};

const int kRainBonus = 8;

/**
 * @brief Gets local calendar fields using the shared time conversion.
 * @param time The time point.
 * @return The local calendar time.
 * @note Conversion is owned by `parkere::common::time::toLocalCalendarTime`.
 * @note Retains the zero-initialized calendar fields if conversion fails.
 */
std::tm toLocalTime(TimePoint time)
{
    std::tm local{};
    static_cast<void>(::parkere::common::time::toLocalCalendarTime(time, local));
    return local;
}

// Identifies a calendar day, used as a seed for day-to-day variation.
/**
 * @brief Creates a stable integer key for a local calendar day.
 * @param local The local calendar time.
 * @return The year/day-of-year key.
 */
int dayKeyOf(const std::tm& local)
{
    return local.tm_year * 1000 + local.tm_yday;
}

/**
 * @brief Mixes an integer into a deterministic pseudo-random value.
 * @param x The input value.
 * @return The mixed value.
 */
std::uint32_t hash(std::uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

/**
 * @brief Gets the typical occupancy score for a weekday and hour.
 * @param weekday The local weekday from 0 to 6.
 * @param hour The local hour from 0 to 23.
 * @return The configured base score.
 */
int baseScore(int weekday, int hour)
{
    if (weekday == 0)
        return kSundayProfile[hour];
    if (weekday == 6)
        return kSaturdayProfile[hour];
    return kWeekdayProfile[hour];
}

// Traffic above or below the usual level of the day, -5...5.
/**
 * @brief Gets the deterministic traffic variation for a day.
 * @param dayKey The local calendar-day key.
 * @return The deviation from -5 to 5.
 */
int trafficDeviation(int dayKey)
{
    return static_cast<int>(hash(static_cast<std::uint32_t>(dayKey) * 7U + 1U) % 11U) - 5;
}

// About every third day has a few hours of rain.
/**
 * @brief Gets deterministic precipitation for a day and hour.
 * @param dayKey The local calendar-day key.
 * @param hour The local hour from 0 to 23.
 * @return Precipitation in millimeters per hour.
 */
double precipitation(int dayKey, int hour)
{
    const std::uint32_t h = hash(static_cast<std::uint32_t>(dayKey));
    if (h % 3U != 0U)
        return 0.0;
    const int start = static_cast<int>((h >> 4) % 24U);
    const int length = 3 + static_cast<int>((h >> 9) % 6U);
    if (hour < start || hour >= start + length)
        return 0.0;
    return 0.3 + static_cast<double>((h >> 13) % 18U) / 10.0;
}

/**
 * @brief Maps a score to its occupancy level.
 * @param score The occupancy score from 0 to 100.
 * @return The corresponding occupancy level.
 * @policy Classification is owned by `parkere::common::ScoreLevelPolicy`.
 */
OccupancyLevel levelFor(int score)
{
    const ::parkere::common::ScoreLevel level =
        ::parkere::common::ScoreLevelPolicy{}.levelFor(static_cast<double>(score));
    switch (level) {
    case ::parkere::common::ScoreLevel::Low:
        return OccupancyLevel::LikelyFree;
    case ::parkere::common::ScoreLevel::Medium:
        return OccupancyLevel::FillingUp;
    case ::parkere::common::ScoreLevel::High:
    case ::parkere::common::ScoreLevel::Full:
        return OccupancyLevel::LikelyFull;
    case ::parkere::common::ScoreLevel::Unknown:
        return OccupancyLevel::Unknown;
    }
    return OccupancyLevel::Unknown;
}

} // namespace

MockParkereAPI::MockParkereAPI()
{
    for (const StationSpec& spec : kStations) {
        stations_.push_back({spec.id, spec.name, {spec.longitude, spec.latitude}, 0});
        stationScales_.push_back(spec.scale);
    }

    for (const AreaSpec& spec : kAreas) {
        ParkingArea area;
        area.data.name = spec.name;
        area.zone = spec.zone;
        area.paymentType = spec.paymentType;
        area.data.polygon.id = ParkingAreaId{spec.id};
        if (spec.capacity)
            area.data.polygon.capacity = static_cast<double>(*spec.capacity);
        area.data.polygon.vertices = {
            {spec.longitude - spec.halfWidth, spec.latitude - spec.halfHeight},
            {spec.longitude + spec.halfWidth, spec.latitude - spec.halfHeight},
            {spec.longitude + spec.halfWidth, spec.latitude + spec.halfHeight},
            {spec.longitude - spec.halfWidth, spec.latitude + spec.halfHeight},
        };

        parkere::geo::GeoPoint& center = area.data.polygon.centroid;
        for (const parkere::geo::GeoPoint& point : area.data.polygon.vertices) {
            center.lat += point.lat;
            center.lon += point.lon;
        }
        center.lat /= static_cast<double>(area.data.polygon.vertices.size());
        center.lon /= static_cast<double>(area.data.polygon.vertices.size());

        // Each area is linked to the nearest traffic station
        AreaProfile profile;
        profile.offset = spec.offset;
        profile.hasEstimate = spec.hasEstimate;
        double nearest = -1.0;
        for (std::size_t i = 0; i < stations_.size(); ++i) {
            const double dLat = stations_[i].position.lat - center.lat;
            const double dLon = (stations_[i].position.lon - center.lon) * 0.48;
            const double distance = dLat * dLat + dLon * dLon;
            if (nearest < 0.0 || distance < nearest) {
                nearest = distance;
                profile.stationIndex = static_cast<int>(i);
            }
        }

        areas_.push_back(area);
        profiles_.push_back(profile);
    }
}

std::vector<ParkingArea> MockParkereAPI::parkingAreas() const
{
    return areas_;
}

std::vector<TrafficStation> MockParkereAPI::trafficStations(TimePoint time) const
{
    const std::tm local = toLocalTime(time);
    const int dayKey = dayKeyOf(local);

    std::vector<TrafficStation> result = stations_;
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i].volume = stationVolume(static_cast<int>(i), local.tm_wday, dayKey, local.tm_hour);
    return result;
}

std::optional<OccupancyEstimate> MockParkereAPI::estimateFor(const ParkingAreaId& areaId,
                                                             TimePoint time) const
{
    const int index = areaIndex(areaId);
    if (index < 0 || !profiles_[index].hasEstimate)
        return std::nullopt;

    const std::tm local = toLocalTime(time);
    const int score = areaScore(index, local.tm_wday, dayKeyOf(local), local.tm_hour);
    return OccupancyEstimate{areaId, score, levelFor(score), time, time, 1.0};
}

DailyProfile MockParkereAPI::dailyProfile(const ParkingAreaId& areaId, TimePoint date) const
{
    DailyProfile profile;
    profile.areaId = areaId;

    const int index = areaIndex(areaId);
    if (index < 0 || !profiles_[index].hasEstimate)
        return profile;

    const std::tm local = toLocalTime(date);
    const int dayKey = dayKeyOf(local);
    for (int hour = 0; hour < 24; ++hour) {
        HourlyProfilePoint point;
        point.hour = hour;
        point.occupancyScore = areaScore(index, local.tm_wday, dayKey, hour);
        point.trafficVolume = stationVolume(profiles_[index].stationIndex, local.tm_wday, dayKey, hour);
        point.precipitation = precipitation(dayKey, hour);
        profile.hours.push_back(point);
    }
    return profile;
}

void MockParkereAPI::requestUpdate()
{
    if (updatePending_)
        return;
    updatePending_ = true;

    QTimer::singleShot(updateDelay_, &timerContext_, [this]() {
        updatePending_ = false;
        const DataStatus status = failUpdates_
            ? DataStatus{false, "Simulated network error"}
            : DataStatus{true, "Mock data loaded"};

        // Copy, so that a listener may add listeners while being notified
        const std::vector<UpdateListener> listeners = listeners_;
        for (const UpdateListener& listener : listeners)
            listener(status);
    });
}

void MockParkereAPI::addUpdateListener(UpdateListener listener)
{
    if (listener)
        listeners_.push_back(std::move(listener));
}

void MockParkereAPI::setUpdateDelay(std::chrono::milliseconds delay)
{
    updateDelay_ = delay;
}

void MockParkereAPI::setFailUpdates(bool fail)
{
    failUpdates_ = fail;
}

int MockParkereAPI::areaIndex(const ParkingAreaId& areaId) const
{
    const auto it = std::find_if(areas_.begin(), areas_.end(),
                                 [&](const ParkingArea& area) {
                                     return area.data.polygon.id == areaId;
                                 });
    return it == areas_.end() ? -1 : static_cast<int>(it - areas_.begin());
}

int MockParkereAPI::stationVolume(int stationIndex, int weekday, int dayKey, int hour) const
{
    const double usual = 150.0 + 12.0 * baseScore(weekday, hour);
    const double deviation = 1.0 + trafficDeviation(dayKey) / 50.0;
    return static_cast<int>(std::lround(stationScales_[stationIndex] * usual * deviation));
}

// Score = base profile by time + area offset + traffic factor + weather factor
int MockParkereAPI::areaScore(int index, int weekday, int dayKey, int hour) const
{
    int score = baseScore(weekday, hour) + profiles_[index].offset + trafficDeviation(dayKey);
    if (precipitation(dayKey, hour) > 0.0)
        score += kRainBonus;
    return std::clamp(score, 0, 100);
}
