#pragma once

#include "IParkereAPI.h"

#include <QObject>

#include <chrono>
#include <vector>

// Test implementation of IParkereAPI with fixed parking areas in Tampere city
// centre and deterministic, made-up estimates. Lets the UI be developed and
// tested without the backend.
class MockParkereAPI : public IParkereAPI {
public:
    MockParkereAPI();

    std::vector<ParkingArea> parkingAreas() const override;
    std::vector<ParkingFacility> parkingFacilities() const override { return {}; }
    std::vector<TrafficStation> trafficStations(TimePoint time) const override;
    std::optional<OccupancyEstimate> estimateFor(const std::string& areaId,
                                                 TimePoint time) const override;
    DailyProfile dailyProfile(const std::string& areaId, TimePoint date) const override;
    void requestUpdate() override;
    void addUpdateListener(UpdateListener listener) override;

    // Test controls, not part of IParkereAPI.
    void setUpdateDelay(std::chrono::milliseconds delay);
    void setFailUpdates(bool fail);

private:
    struct AreaProfile {
        int offset = 0;           // Added to the base score of the area
        bool hasEstimate = true;  // False: estimateFor() returns no estimate
        int stationIndex = 0;     // Nearest traffic station
    };

    int areaIndex(const std::string& areaId) const;
    int stationVolume(int stationIndex, int weekday, int dayKey, int hour) const;
    int areaScore(int index, int weekday, int dayKey, int hour) const;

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
