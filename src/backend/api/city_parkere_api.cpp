#include "backend/api/city_parkere_api.hpp"

#include <utility>

namespace parkere::backend {

CityParkereAPI::CityParkereAPI(IParkereAPI& helsinki, IParkereAPI& tampere)
    : helsinki_(helsinki), tampere_(tampere) {}

void CityParkereAPI::setCity(const std::string& city) {
    std::lock_guard<std::mutex> lock(cityMutex_);
    if (city == "Helsinki" || city == "Tampere")
        city_ = city;
}

IParkereAPI& CityParkereAPI::active() const {
    std::lock_guard<std::mutex> lock(cityMutex_);
    return city_ == "Tampere" ? tampere_ : helsinki_;
}

std::vector<::ParkingArea> CityParkereAPI::parkingAreas() const {
    return active().parkingAreas();
}

std::vector<::ParkingFacility> CityParkereAPI::parkingFacilities() const {
    return active().parkingFacilities();
}

std::vector<::TrafficStation> CityParkereAPI::trafficStations(::TimePoint time) const {
    return active().trafficStations(time);
}

std::optional<::OccupancyEstimate> CityParkereAPI::estimateFor(const std::string& areaId,
                                                               ::TimePoint time) const {
    return active().estimateFor(areaId, time);
}

::DailyProfile CityParkereAPI::dailyProfile(const std::string& areaId, ::TimePoint date) const {
    return active().dailyProfile(areaId, date);
}

void CityParkereAPI::requestUpdate() {
    active().requestUpdate();
}

void CityParkereAPI::addUpdateListener(UpdateListener listener) {
    std::lock_guard<std::mutex> lock(listenersMutex_);
    listeners_.push_back(std::move(listener));

    helsinki_.addUpdateListener([this](const DataStatus& status) {
        std::lock_guard<std::mutex> cityLock(cityMutex_);
        if (city_ != "Helsinki")
            return;
        std::lock_guard<std::mutex> listenerLock(listenersMutex_);
        for (const auto& listener : listeners_)
            listener(status);
    });

    tampere_.addUpdateListener([this](const DataStatus& status) {
        std::lock_guard<std::mutex> cityLock(cityMutex_);
        if (city_ != "Tampere")
            return;
        std::lock_guard<std::mutex> listenerLock(listenersMutex_);
        for (const auto& listener : listeners_)
            listener(status);
    });
}

} // namespace parkere::backend
