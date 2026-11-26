/**
 * @file city_parkere_api.cpp
 * @brief Implements city selection and update-listener forwarding.
 */

#include "backend/api/city_parkere_api.hpp"

#include <exception>
#include <iostream>
#include <mutex>
#include <utility>
#include <vector>

namespace parkere::backend {

/**
 * @brief Holds callback state independently of the CityParkereAPI lifetime.
 */
struct CityParkereAPI::ListenerState {
    std::mutex mutex;
    std::string city{"Helsinki"};
    std::vector<UpdateListener> listeners;
};

CityParkereAPI::CityParkereAPI(HelsinkiApi helsinki, TampereApi tampere)
    : helsinki_(helsinki.api), tampere_(tampere.api),
      listenerState_(std::make_shared<ListenerState>()) {
    const std::weak_ptr<ListenerState> weakState = listenerState_;
    helsinki_.addUpdateListener([weakState](const DataStatus& status) {
        dispatchListenerCallbacks(weakState, "Helsinki", status);
    });
    tampere_.addUpdateListener([weakState](const DataStatus& status) {
        dispatchListenerCallbacks(weakState, "Tampere", status);
    });
}

void CityParkereAPI::setCity(const std::string& city) {
    if (city != "Helsinki" && city != "Tampere")
        return;

    const std::lock_guard<std::mutex> lock(listenerState_->mutex);
    listenerState_->city = city;
}

IParkereAPI& CityParkereAPI::active() const {
    const std::lock_guard<std::mutex> lock(listenerState_->mutex);
    return listenerState_->city == "Tampere" ? tampere_ : helsinki_;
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
    if (!listener) {
        std::cerr << "CityParkereAPI: ignored an empty update listener\n";
        return;
    }

    const std::lock_guard<std::mutex> lock(listenerState_->mutex);
    listenerState_->listeners.push_back(std::move(listener));
}

void CityParkereAPI::dispatchListenerCallbacks(const std::weak_ptr<ListenerState>& weakState,
                                               const char* city,
                                               const DataStatus& status) {
    const std::shared_ptr<ListenerState> state = weakState.lock();
    if (!state)
        return;

    std::vector<UpdateListener> listeners;
    {
        const std::lock_guard<std::mutex> lock(state->mutex);
        if (state->city != city)
            return;
        listeners = state->listeners;
    }

    for (const UpdateListener& listener : listeners) {
        try {
            listener(status);
        } catch (const std::exception& error) {
            std::cerr << "CityParkereAPI update listener threw: " << error.what() << '\n';
        } catch (...) {
            std::cerr << "CityParkereAPI update listener threw a non-standard exception\n";
        }
    }
}

} // namespace parkere::backend
