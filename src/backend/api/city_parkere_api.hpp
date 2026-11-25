#pragma once

#include "model/ICitySelector.h"
#include "model/IParkereAPI.h"

#include <mutex>
#include <string>
#include <vector>

namespace parkere::backend {

class CityParkereAPI final : public IParkereAPI, public ICitySelector {
public:
    CityParkereAPI(IParkereAPI& helsinki, IParkereAPI& tampere);

    void setCity(const std::string& city) override;

    std::vector<::ParkingArea> parkingAreas() const override;
    std::vector<::ParkingFacility> parkingFacilities() const override;
    std::vector<::TrafficStation> trafficStations(::TimePoint time) const override;
    std::optional<::OccupancyEstimate> estimateFor(const std::string& areaId,
                                                   ::TimePoint time) const override;
    ::DailyProfile dailyProfile(const std::string& areaId, ::TimePoint date) const override;
    void requestUpdate() override;
    void addUpdateListener(UpdateListener listener) override;

private:
    IParkereAPI& active() const;

    IParkereAPI& helsinki_;
    IParkereAPI& tampere_;
    mutable std::mutex cityMutex_;
    std::string city_{"Helsinki"};
    mutable std::mutex listenersMutex_;
    std::vector<UpdateListener> listeners_;
};

} // namespace parkere::backend
