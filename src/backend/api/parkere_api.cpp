#include "backend/api/parkere_api.hpp"
#include "backend/adapters/fintraffic_facility_source.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <utility>

namespace parkere::backend {
namespace {

/** Converts backend estimate classes to the existing UI contract. */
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

double confidenceFor(::TimePoint sourceTime, ::TimePoint now) {
    constexpr auto confidenceLifetime = std::chrono::hours{5};
    const auto age = std::max(now - sourceTime, ::TimePoint::duration::zero());
    const double ageSeconds = std::chrono::duration<double>(age).count();
    const double lifetimeSeconds = std::chrono::duration<double>(confidenceLifetime).count();

    // TODO: Also account for maximum parking duration in ParkingDisc areas when available.
    return std::clamp(1.0 - ageSeconds / lifetimeSeconds, 0.0, 1.0);
}

/** Converts a stored polygon score to the UI estimate, preserving the requested instant. */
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
    areas.reserve(loadedPolygons_.size());
    for (const auto& polygon : loadedPolygons_) {
        ::ParkingArea area;
        area.name = polygon.displayName;
        area.zone.clear();
        area.paymentType = PaymentType::Unknown;
        area.polygon = polygon;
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

    struct StationVolume {
        ::TrafficStation station;
        double volume{0.0};
    };

    std::vector<StationVolume> stations;
    for (const SensorTraffic& traffic : snapshot->traffic) {
        const auto sensor = std::find_if(
            estimationService_.sensors().begin(),
            estimationService_.sensors().end(),
            [&](const DirectedSensor& item) {
                return item.id == traffic.sensorId && item.direction == traffic.direction;
            });
        if (sensor == estimationService_.sensors().end())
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

    const auto dayStart = std::chrono::floor<std::chrono::days>(date);
    const auto nextDay = dayStart + std::chrono::days{1};
    const TimePoint historyStart = std::chrono::time_point_cast<std::chrono::seconds>(dayStart);
    const TimePoint historyEnd = std::chrono::time_point_cast<std::chrono::seconds>(nextDay);
    const auto snapshots = history_.range(historyStart, historyEnd);

    for (int hour = 0; hour < 24; ++hour) {
        const auto hourStart = dayStart + std::chrono::hours{hour};
        const auto hourEnd = hourStart + std::chrono::hours{1};
        const auto snapshot = std::find_if(
            snapshots.rbegin(), snapshots.rend(),
            [&](const BinSnapshot& item) {
                return item.bin.start < hourEnd && hourStart < item.bin.end();
            });

        if (snapshot == snapshots.rend())
            continue;

        const auto polygon = std::find_if(
            snapshot->polygons.begin(), snapshot->polygons.end(),
            [&](const PolygonOccupancy& item) { return item.polygonId == areaId; });
        if (polygon == snapshot->polygons.end())
            continue;

        ::HourlyProfilePoint point;
        point.hour = hour;
        point.occupancyScore = polygon->score ? static_cast<int>(std::lround(*polygon->score)) : 0;
        const double boundedTrafficVolume = std::clamp(
            polygon->trafficVolume, 0.0, static_cast<double>(std::numeric_limits<int>::max()));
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
                        loadedPolygons_ = estimationService_.polygons();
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
    std::lock_guard<std::mutex> lock(listenersMutex_);
    listeners_.push_back(std::move(listener));
}

void ParkereAPI::notifyListeners(const DataStatus& status) {
    std::vector<UpdateListener> listeners;
    {
        std::lock_guard<std::mutex> lock(listenersMutex_);
        listeners = listeners_;
    }
    for (const auto& listener : listeners)
        listener(status);
}

} // namespace parkere::backend
