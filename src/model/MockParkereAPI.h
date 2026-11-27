#pragma once

/**
 * @file MockParkereAPI.h
 * @brief Declares deterministic mock parking data for UI development.
 */

#include "contract/IParkereAPI.h"

#include <QObject>

#include <chrono>
#include <vector>

/**
 * @brief Implements IParkereAPI with fixed areas and deterministic mock data.
 * @note Update delay and failure controls are provided for UI development.
 */
class MockParkereAPI : public IParkereAPI {
public:
    /**
     * @brief Creates mock areas and traffic stations.
     */
    MockParkereAPI();

    /**
     * @brief Gets the mock parking areas.
     * @return The configured areas.
     */
    [[nodiscard]] std::vector<ParkingArea> parkingAreas() const override;

    /**
     * @brief Gets mock parking facilities.
     * @return An empty vector; this mock has no facility data.
     */
    [[nodiscard]] std::vector<ParkingFacility> parkingFacilities() const override { return {}; }

    /**
     * @brief Gets mock traffic stations at a time.
     * @param time The requested time.
     * @return The stations with generated volumes.
     */
    [[nodiscard]] std::vector<TrafficStation> trafficStations(TimePoint time) const override;

    /**
     * @brief Gets an area's mock occupancy estimate.
     * @param areaId The parking-area identifier.
     * @param time The requested time.
     * @return The estimate, or an empty optional if unavailable.
     */
    [[nodiscard]] std::optional<OccupancyEstimate> estimateFor(const ParkingAreaId& areaId,
                                                               TimePoint time) const override;

    /**
     * @brief Gets the mock hourly profile for a local calendar day.
     * @param areaId The parking-area identifier.
     * @param date Any moment in the requested day.
     * @return The profile, or one with no hours if unavailable.
     */
    [[nodiscard]] DailyProfile dailyProfile(const ParkingAreaId& areaId,
                                            TimePoint date) const override;

    /**
     * @brief Schedules an asynchronous mock update.
     */
    void requestUpdate() override;

    /**
     * @brief Registers a listener for mock update results.
     * @param listener The callback to notify.
     */
    void addUpdateListener(UpdateListener listener) override;

    /**
     * @brief [TEST CONTROL] Sets the delay before a mock update completes.
     * @param delay The completion delay.
     */
    void setUpdateDelay(std::chrono::milliseconds delay);

    /**
     * @brief [TEST CONTROL] Controls whether mock updates report failure.
     * @param fail True to report a simulated error.
     */
    void setFailUpdates(bool fail);

private:
    /**
     * @brief Stores mock occupancy behavior for one area.
     */
    struct AreaProfile {
        int offset = 0;           // Added to the base score of the area
        bool hasEstimate = true;  // False: estimateFor() returns no estimate
        int stationIndex = 0;     // Nearest traffic station
    };

    /**
     * @brief Finds an area by its identifier.
     * @param areaId The parking-area identifier.
     * @return Its index, or -1 if it is unknown.
     */
    [[nodiscard]] int areaIndex(const ParkingAreaId& areaId) const;

    /**
     * @brief Calculates a station's mock traffic volume.
     * @param stationIndex The station index.
     * @param weekday The local weekday, from 0 to 6.
     * @param dayKey The local calendar-day key.
     * @param hour The local hour, from 0 to 23.
     * @return The volume in vehicles per hour.
     */
    [[nodiscard]] int stationVolume(int stationIndex, int weekday, int dayKey, int hour) const;

    /**
     * @brief Calculates an area's mock occupancy score.
     * @param index The area index.
     * @param weekday The local weekday, from 0 to 6.
     * @param dayKey The local calendar-day key.
     * @param hour The local hour, from 0 to 23.
     * @return The score in the range 0 to 100.
     */
    [[nodiscard]] int areaScore(int index, int weekday, int dayKey, int hour) const;

    std::vector<ParkingArea> areas_;
    std::vector<AreaProfile> profiles_;
    std::vector<TrafficStation> stations_;
    std::vector<double> stationScales_;

    std::vector<UpdateListener> listeners_;
    bool updatePending_ = false;
    std::chrono::milliseconds updateDelay_{600};
    bool failUpdates_ = false;
    QObject timerContext_;    // Cancels a pending update when the mock is destroyed
};
