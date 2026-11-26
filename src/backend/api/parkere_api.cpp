/**
 * @file parkere_api.cpp
 * @brief Implements the UI-facing API over backend history and services.
 */

#include "backend/api/parkere_api.hpp"
#include "backend/adapters/fintraffic_facility_source.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace parkere::backend {
namespace {

/**
 * @brief Maps backend occupancy levels to the UI's coarser categories.
 * @param level Backend occupancy level.
 * @return Corresponding UI occupancy level.
 */
::OccupancyLevel toUiLevel(backend::OccupancyLevel level) {
    switch (level) {
    case backend::OccupancyLevel::Unknown:
        return ::OccupancyLevel::Unknown;
    case backend::OccupancyLevel::Low:
        return ::OccupancyLevel::LikelyFree;
    case backend::OccupancyLevel::Medium:
        return ::OccupancyLevel::FillingUp;
    case backend::OccupancyLevel::High:
    case backend::OccupancyLevel::Full:
        return ::OccupancyLevel::LikelyFull;
    }
    return ::OccupancyLevel::Unknown;
}

/**
 * @brief Decreases confidence as the source estimate becomes older.
 * @param sourceTime Time when the source bin ended.
 * @param now Current system time.
 * @return Confidence from zero to one.
 */
double confidenceFor(::TimePoint sourceTime, ::TimePoint now) {
    constexpr auto confidenceLifetime = std::chrono::hours{5};
    const auto age = std::max(now - sourceTime, ::TimePoint::duration::zero());
    const double ageSeconds = std::chrono::duration<double>(age).count();
    const double lifetimeSeconds = std::chrono::duration<double>(confidenceLifetime).count();

    // TODO: Also account for maximum parking duration in ParkingDisc areas when available.
    return std::clamp(1.0 - ageSeconds / lifetimeSeconds, 0.0, 1.0);
}

/**
 * @brief Converts a system time point to the process-local calendar time.
 * @param time System-clock time point.
 * @return Local calendar representation of the time point.
 */
std::tm localCalendarTime(::TimePoint time) {
    const std::time_t value = std::chrono::system_clock::to_time_t(time);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &value) != 0)
        throw std::runtime_error("Unable to convert time to local calendar time");
#else
    if (localtime_r(&value, &local) == nullptr)
        throw std::runtime_error("Unable to convert time to local calendar time");
#endif
    return local;
}

/**
 * @brief Converts local calendar midnight to a system time point.
 * @param localDate Local calendar date; its time-of-day fields are ignored.
 * @return System time point for local midnight.
 */
::TimePoint localMidnight(std::tm localDate) {
    localDate.tm_hour = 0;
    localDate.tm_min = 0;
    localDate.tm_sec = 0;
    localDate.tm_isdst = -1;
    const std::time_t value = std::mktime(&localDate);
    if (value == static_cast<std::time_t>(-1))
        throw std::runtime_error("Unable to determine local calendar-day boundary");
    return std::chrono::time_point_cast<::TimePoint::duration>(
        std::chrono::system_clock::from_time_t(value));
}

/**
 * @brief Converts a stored polygon score to the UI estimate.
 * @param areaId Parking-area identifier.
 * @param time Requested estimate time.
 * @param sourceTime End of the history bin used for the estimate.
 * @param polygon Stored estimate for the polygon.
 * @param levels Policy mapping the score to an occupancy level.
 * @return The UI estimate, or empty when the score is unavailable or invalid.
 */
std::optional<::OccupancyEstimate> toEstimate(const std::string& areaId,
                                              ::TimePoint time,
                                              ::TimePoint sourceTime,
                                              const PolygonOccupancy& polygon,
                                              const ScoreLevelPolicy& levels) {
    if (!polygon.score || !std::isfinite(*polygon.score))
        return std::nullopt;

    const int score = static_cast<int>(std::lround(*polygon.score));
    const auto level = levels.levelFor(*polygon.score);
    const double confidence = confidenceFor(sourceTime, std::chrono::system_clock::now());
    return ::OccupancyEstimate{areaId, score, toUiLevel(level), time, sourceTime, confidence};
}

} // namespace

ParkereAPI::ParkereAPI(IEstimateHistoryStore& history,
                       OccupancyEstimationService& estimationService,
                       ScoreLevelPolicy levels,
                       FintrafficFacilitySource* facilities)
    : history_(history),
      estimationService_(estimationService),
      levels_(levels),
      facilitySource_(facilities) {}

ParkereAPI::~ParkereAPI() {
    if (updateThread_.joinable())
        updateThread_.join();
}

std::vector<::ParkingArea> ParkereAPI::parkingAreas() const {
    std::lock_guard<std::mutex> lock(areasMutex_);

    std::vector<::ParkingArea> areas;
    areas.reserve(loadedAreas_.size());
    for (const ParkingAreaData& areaData : loadedAreas_) {
        ::ParkingArea area;
        area.zone.clear();
        area.paymentType = PaymentType::Unknown;
        area.data = areaData;
        areas.push_back(area);
    }
    return areas;
}

std::vector<::ParkingFacility> ParkereAPI::parkingFacilities() const {
    std::lock_guard<std::mutex> lock(areasMutex_);
    return loadedFacilities_;
}

std::vector<::TrafficStation> ParkereAPI::trafficStations(::TimePoint time) const {
    const TimePoint historyTime = std::chrono::time_point_cast<std::chrono::seconds>(time);
    const auto snapshot = history_.at(historyTime);

    if (!snapshot)
        return {};//returns empy if history is empty

    const std::vector<DirectedSensor> sensors = estimationService_.sensors();
    /**
     * @brief Holds a station's UI data and accumulated directional volume.
     */
    struct StationVolume {
        ::TrafficStation station;
        double volume{0.0};
    };

    std::vector<StationVolume> stations;
    for (const SensorTraffic& traffic : snapshot->traffic) {
        const auto sensor = std::find_if(
            sensors.begin(),
            sensors.end(),
            [&](const DirectedSensor& item) {
                return item.id == traffic.sensorId && item.direction == traffic.direction;
            });
        if (sensor == sensors.end())
            continue;

        auto station = std::find_if(
            stations.begin(), stations.end(),
            [&](const StationVolume& item) { return item.station.id == sensor->id; });
        if (station == stations.end()) {
            stations.push_back({{sensor->id, sensor->id, sensor->position, 0}, traffic.volume});
        } else {
            station->volume += traffic.volume;
        }
    }

    std::vector<::TrafficStation> result;
    result.reserve(stations.size());
    for (StationVolume& station : stations) {
        station.station.volume = static_cast<int>(std::lround(station.volume));
        result.push_back(std::move(station.station));
    }
    return result;
}

std::optional<::OccupancyEstimate> ParkereAPI::estimateFor(const std::string& areaId,
                                                           ::TimePoint time) const {
    const TimePoint historyTime = std::chrono::time_point_cast<std::chrono::seconds>(time);
    auto snapshot = history_.at(historyTime);
    if (!snapshot)
        snapshot = history_.latest();
    if (!snapshot)
        return std::nullopt;

    const auto polygon = std::find_if(snapshot->polygons.begin(), snapshot->polygons.end(),
                                      [&](const PolygonOccupancy& item) {
                                          return item.polygonId == areaId;
                                      });
    if (polygon == snapshot->polygons.end())
        return std::nullopt;

    return toEstimate(areaId, time, snapshot->bin.end(), *polygon, levels_);
}

::DailyProfile ParkereAPI::dailyProfile(const std::string& areaId, ::TimePoint date) const {
    ::DailyProfile profile;
    profile.areaId = areaId;

    const std::tm localDate = localCalendarTime(date);
    const TimePoint historyStart = std::chrono::time_point_cast<TimePoint::duration>(
        localMidnight(localDate));
    std::tm nextLocalDate = localDate;
    ++nextLocalDate.tm_mday;
    const TimePoint historyEnd = std::chrono::time_point_cast<TimePoint::duration>(
        localMidnight(nextLocalDate));
    const auto snapshots = history_.range(historyStart, historyEnd);

    /**
     * @brief Accumulates one local hour's duration-weighted profile values.
     */
    struct HourAccumulator {
        double sampleWeight{0.0};
        double scoreWeight{0.0};
        double weightedScore{0.0};
        double trafficWeight{0.0};
        double weightedTraffic{0.0};
    };
    std::array<HourAccumulator, 24> hourly;

    for (const BinSnapshot& snapshot : snapshots) {
        const TimePoint overlapStart = std::max(snapshot.bin.start, historyStart);
        const TimePoint overlapEnd = std::min(snapshot.bin.end(), historyEnd);
        if (overlapStart >= overlapEnd)
            continue;

        const TimePoint midpoint = overlapStart + (overlapEnd - overlapStart) / 2;
        const std::tm localSampleTime = localCalendarTime(midpoint);
        if (localSampleTime.tm_year != localDate.tm_year
            || localSampleTime.tm_yday != localDate.tm_yday
            || localSampleTime.tm_hour < 0 || localSampleTime.tm_hour >= 24) {
            continue;
        }

        const auto polygon = std::find_if(
            snapshot.polygons.begin(), snapshot.polygons.end(),
            [&](const PolygonOccupancy& item) { return item.polygonId == areaId; });
        if (polygon == snapshot.polygons.end())
            continue;

        const double weight = std::chrono::duration<double>(overlapEnd - overlapStart).count();
        HourAccumulator& accumulator =
            hourly[static_cast<std::size_t>(localSampleTime.tm_hour)];
        accumulator.sampleWeight += weight;
        if (polygon->score && std::isfinite(*polygon->score)) {
            accumulator.weightedScore += *polygon->score * weight;
            accumulator.scoreWeight += weight;
        }
        if (std::isfinite(polygon->trafficVolume)) {
            const double boundedTrafficVolume = std::clamp(
                polygon->trafficVolume,
                0.0,
                static_cast<double>(std::numeric_limits<int>::max()));
            accumulator.weightedTraffic += boundedTrafficVolume * weight;
            accumulator.trafficWeight += weight;
        }
    }

    for (int hour = 0; hour < 24; ++hour) {
        const HourAccumulator& accumulator = hourly[static_cast<std::size_t>(hour)];
        if (accumulator.sampleWeight <= 0.0)
            continue;

        ::HourlyProfilePoint point;
        point.hour = hour;
        point.occupancyScore = accumulator.scoreWeight > 0.0
            ? static_cast<int>(std::lround(accumulator.weightedScore / accumulator.scoreWeight))
            : 0;
        const double averageTraffic = accumulator.trafficWeight > 0.0
            ? accumulator.weightedTraffic / accumulator.trafficWeight
            : 0.0;
        const double boundedTrafficVolume = std::clamp(
            averageTraffic, 0.0, static_cast<double>(std::numeric_limits<int>::max()));
        point.trafficVolume = static_cast<int>(std::lround(boundedTrafficVolume));
        point.precipitation = 0.0;
        profile.hours.push_back(point);
    }

    return profile;
}

void ParkereAPI::requestUpdate() {
    std::thread completedThread;
    {
        std::lock_guard<std::mutex> lock(updateMutex_);
        if (updateInProgress_)
            return;
        if (updateThread_.joinable())
            completedThread = std::move(updateThread_);
        updateInProgress_ = true;
    }
    if (completedThread.joinable())
        completedThread.join();

    {
        std::lock_guard<std::mutex> lock(updateMutex_);
        updateThread_ = std::thread([this]() {
            DataStatus result{false, "Estimation update failed"};
            try {
                if (!initialized_) {
                    const Status initialization = estimationService_.initialize();
                    {
                        std::lock_guard<std::mutex> lock(areasMutex_);
                        loadedAreas_ = estimationService_.areas();
                    }
                    if (!initialization.ok()) {
                        result.message = initialization.error()->message;
                    } else {
                        initialized_ = true;
                    }
                }

                if (initialized_) {
                    const Status update = estimationService_.onTick();
                    if (!update.ok()) {
                        result.message = update.error()->message;
                    } else {
                        const ServiceStatus serviceStatus = estimationService_.status();
                        result.ok = true;
                        result.parkingDataUpdated = true;
                        result.message =
                            "TMS: " + std::to_string(serviceStatus.localFreshTrafficReadings)
                            + " local fresh; used by "
                            + std::to_string(serviceStatus.areasUsingFreshTraffic) + "/"
                            + std::to_string(serviceStatus.totalAreas)
                            + " areas; scores "
                            + std::to_string(serviceStatus.areasWithScores) + "/"
                            + std::to_string(serviceStatus.totalAreas);
                        if (serviceStatus.lastError)
                            result.message += "; limited: " + *serviceStatus.lastError;
                    }
                }
                if (facilitySource_) {
                    const auto facilities = facilitySource_->fetchFacilities();
                    if (facilities.ok()) {
                        std::lock_guard<std::mutex> lock(areasMutex_);
                        loadedFacilities_ = *facilities.value();
                    } else {
                        result.ok = false;
                        result.message = "Fintraffic: " + facilities.error()->message
                            + "; " + result.message;
                    }
                }
            } catch (const std::exception& error) {
                result.ok = false;
                result.message = error.what();
            }

            notifyListeners(result);
            std::lock_guard<std::mutex> lock(updateMutex_);
            updateInProgress_ = false;
        });
    }
}

void ParkereAPI::addUpdateListener(UpdateListener listener) {
    if (!listener) {
        std::cerr << "ParkereAPI: ignored an empty update listener\n";
        return;
    }

    std::lock_guard<std::mutex> lock(listenersMutex_);
    listeners_.push_back(std::move(listener));
}

void ParkereAPI::notifyListeners(const DataStatus& status) {
    std::vector<UpdateListener> listeners;
    {
        std::lock_guard<std::mutex> lock(listenersMutex_);
        listeners = listeners_;
    }
    for (const auto& listener : listeners) {
        try {
            listener(status);
        } catch (const std::exception& error) {
            std::cerr << "ParkereAPI update listener threw: " << error.what() << '\n';
        } catch (...) {
            std::cerr << "ParkereAPI update listener threw a non-standard exception\n";
        }
    }
}

} // namespace parkere::backend
