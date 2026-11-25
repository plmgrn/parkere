#pragma once

// Interface through which the UI uses the backend (ParkereAPI).
// The real ParkereAPI and MockParkereAPI implement it; the Controller depends
// only on this interface. Kept free of Qt.
// Status: planned, not yet agreed with the group.

#include "ParkingTypes.h"
#include "ParkingFacility.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

class IParkereAPI {
public:
    // Called with the result when a data update finishes or fails.
    using UpdateListener = std::function<void(const DataStatus&)>;

    virtual ~IParkereAPI() = default;

    // All parking areas.
    virtual std::vector<ParkingArea> parkingAreas() const = 0;

    // Parking facilities and their most recent reported availability.
    virtual std::vector<ParkingFacility> parkingFacilities() const = 0;

    // Traffic measurement stations and their volumes at the given time.
    virtual std::vector<TrafficStation> trafficStations(TimePoint time) const = 0;

    // Occupancy estimate of an area at the given time.
    // Empty if the area is unknown or no estimate can be made.
    virtual std::optional<OccupancyEstimate> estimateFor(const std::string& areaId,
                                                         TimePoint time) const = 0;

    // Hourly profile of an area for one day. `date` can be any moment of that
    // day in local time. The profile has no hours if the area is unknown or
    // no estimate can be made for it.
    virtual DailyProfile dailyProfile(const std::string& areaId, TimePoint date) const = 0;

    // Starts fetching the data. Listeners are notified when it is done.
    virtual void requestUpdate() = 0;

    // Observer: registers a listener for update results.
    // Listeners are called on the main (UI) thread.
    virtual void addUpdateListener(UpdateListener listener) = 0;
};
