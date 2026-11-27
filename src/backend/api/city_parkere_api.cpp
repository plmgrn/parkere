/**
 * @file city_parkere_api.cpp
 * @brief Implements city selection and update-listener forwarding.
 */

#include "backend/api/city_parkere_api.hpp"

#include <exception>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace parkere::backend {

/**
 * @brief Holds callback state independently of the CityParkereAPI lifetime.
 */
struct CityParkereAPI::ListenerState {
    /**
     * @brief Creates callback state with its injected logger.
     * @param logger Thread-safe application logger that outlives this state.
     */
    explicit ListenerState(::parkere::common::ILogger& logger)
        : logger(logger)
    {
    }

    /** @brief Injected logger, which outlives the facade and callback state. */
    ::parkere::common::ILogger& logger;
    std::mutex mutex;
    City city{City::Helsinki};
    std::vector<UpdateListener> listeners;
};

CityParkereAPI::CityParkereAPI(HelsinkiApi helsinki,
                               TampereApi tampere,
                               ::parkere::common::ILogger& logger)
    : helsinki_(helsinki.api), tampere_(tampere.api),
      listenerState_(std::make_shared<ListenerState>(logger)) {
    const std::weak_ptr<ListenerState> weakState = listenerState_;
    helsinki_.addUpdateListener([weakState](const DataStatus& status) {
        dispatchListenerCallbacks(weakState, City::Helsinki, status);
    });
    tampere_.addUpdateListener([weakState](const DataStatus& status) {
        dispatchListenerCallbacks(weakState, City::Tampere, status);
    });
}

void CityParkereAPI::setCity(City city) {
    if (city != City::Helsinki && city != City::Tampere) {
        listenerState_->logger.log(::parkere::common::LogLevel::Warning,
                                   "CityParkereAPI: ignored an invalid city");
        return;
    }

    const std::lock_guard<std::mutex> lock(listenerState_->mutex);
    listenerState_->city = city;
}

IParkereAPI& CityParkereAPI::active() const {
    const std::lock_guard<std::mutex> lock(listenerState_->mutex);
    return listenerState_->city == City::Tampere ? tampere_ : helsinki_;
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

std::optional<::OccupancyEstimate> CityParkereAPI::estimateFor(const ::ParkingAreaId& areaId,
                                                               ::TimePoint time) const {
    return active().estimateFor(areaId, time);
}

::DailyProfile CityParkereAPI::dailyProfile(const ::ParkingAreaId& areaId, ::TimePoint date) const {
    return active().dailyProfile(areaId, date);
}

void CityParkereAPI::requestUpdate() {
    active().requestUpdate();
}

void CityParkereAPI::addUpdateListener(UpdateListener listener) {
    if (!listener) {
        listenerState_->logger.log(::parkere::common::LogLevel::Warning,
                                   "CityParkereAPI: ignored an empty update listener");
        return;
    }

    const std::lock_guard<std::mutex> lock(listenerState_->mutex);
    listenerState_->listeners.push_back(std::move(listener));
}

void CityParkereAPI::dispatchListenerCallbacks(const std::weak_ptr<ListenerState>& weakState,
                                               City city,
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
            state->logger.log(
                ::parkere::common::LogLevel::Error,
                std::string{"CityParkereAPI update listener threw: "} + error.what());
        } catch (...) {
            state->logger.log(
                ::parkere::common::LogLevel::Error,
                "CityParkereAPI update listener threw a non-standard exception");
        }
    }
}

} // namespace parkere::backend
