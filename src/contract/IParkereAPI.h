#pragma once

/**
 * @file IParkereAPI.h
 * @brief Declares the Qt-free API contract shared by the Controller and backend.
 * @note This contract is considered stable for now.
 */

#include "ParkingTypes.h"
#include "ParkingFacility.h"

#include <functional>
#include <optional>
#include <vector>

/**
 * @brief Provides parking, traffic, and estimate data to the UI.
 * @note Time arguments retain the precision of system_clock::time_point. The
 * real backend stores estimates in bins with second-resolution boundaries.
 * @note Update listeners run on the thread that completes the update. Consumers
 * that require UI-thread access must marshal callbacks to that thread.
 */
class IParkereAPI {
public:
    /** @brief Receives the result of a data update. */
    using UpdateListener = std::function<void(const DataStatus&)>;

    IParkereAPI() = default;
    IParkereAPI(const IParkereAPI&) = default;
    IParkereAPI& operator=(const IParkereAPI&) = default;
    IParkereAPI(IParkereAPI&&) = default;
    IParkereAPI& operator=(IParkereAPI&&) = default;

    /**
     * @brief Destroys the API implementation.
     */
    virtual ~IParkereAPI() = default;

    /**
     * @brief Gets all parking areas.
     * @return The parking areas.
     */
    [[nodiscard]] virtual std::vector<ParkingArea> parkingAreas() const = 0;

    /**
     * @brief Gets parking facilities and their latest reported availability.
     * @return The parking facilities.
     */
    [[nodiscard]] virtual std::vector<ParkingFacility> parkingFacilities() const = 0;

    /**
     * @brief Gets traffic stations and their volumes at a time.
     * @param time The requested time.
     * @return The traffic stations and volumes, in vehicles per hour.
     */
    [[nodiscard]] virtual std::vector<TrafficStation> trafficStations(TimePoint time) const = 0;

    /**
     * @brief Gets an area's occupancy estimate at a time.
     * @param areaId The canonical identifier represented by ParkingAreaId.
     * @param time The requested time.
     * @return The estimate, or an empty optional if it is unavailable.
     */
    [[nodiscard]] virtual std::optional<OccupancyEstimate> estimateFor(const ParkingAreaId& areaId,
                                                                       TimePoint time) const = 0;

    /**
     * @brief Gets an area's hourly profile for one local calendar day.
     * @param areaId The canonical identifier represented by ParkingAreaId.
     * @param date Any moment in the requested local day.
     * @return The hourly profile, with no points if unavailable.
     */
    [[nodiscard]] virtual DailyProfile dailyProfile(const ParkingAreaId& areaId,
                                                    TimePoint date) const = 0;

    /**
     * @brief Starts fetching data and notifies listeners when the update finishes.
     */
    virtual void requestUpdate() = 0;

    /**
     * @brief Registers a listener for update results.
     * @param listener The callback to notify on the update-completion thread.
     */
    virtual void addUpdateListener(UpdateListener listener) = 0;
};
