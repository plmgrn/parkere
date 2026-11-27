#pragma once

/**
 * @file city_parkere_api.hpp
 * @brief Declares the city-selecting UI API facade.
 */

#include "contract/ICitySelector.h"
#include "contract/IParkereAPI.h"
#include "common/logger.hpp"

#include <memory>

namespace parkere::backend {

/**
 * @brief Routes API calls and update notifications to the selected city.
 * @policy Borrows wrapped APIs and logger; owns ListenerState with shared_ptr.
 * Callbacks hold weak_ptr references and dispatch temporarily promotes them.
 */
class CityParkereAPI final : public IParkereAPI, public ICitySelector {
public:
    /** @brief The API serving Helsinki. */
    struct HelsinkiApi {
        explicit HelsinkiApi(IParkereAPI& source) : api(source) {}
        IParkereAPI& api;
    };
    /** @brief The API serving Tampere. */
    struct TampereApi {
        explicit TampereApi(IParkereAPI& source) : api(source) {}
        IParkereAPI& api;
    };

    /**
     * @brief Creates a facade for the two city APIs.
     * @param helsinki API used for Helsinki.
     * @param tampere API used for Tampere.
     * @param logger Thread-safe application logger.
     */
    CityParkereAPI(HelsinkiApi helsinki,
                   TampereApi tampere,
                   ::parkere::common::ILogger& logger);

    /**
     * @brief Selects which city API supplies data.
     * @param city Supported city to select.
     */
    void setCity(City city) override;

    /**
     * @brief Gets all parking areas for the selected city.
     * @return The selected city's parking areas.
     */
    [[nodiscard]] std::vector<::ParkingArea> parkingAreas() const override;

    /**
     * @brief Gets parking facilities for the selected city.
     * @return The selected city's parking facilities.
     */
    [[nodiscard]] std::vector<::ParkingFacility> parkingFacilities() const override;

    /**
     * @brief Gets traffic stations for the selected city at a time.
     * @param time Requested time.
     * @return The selected city's traffic stations.
     */
    [[nodiscard]] std::vector<::TrafficStation> trafficStations(::TimePoint time) const override;

    /**
     * @brief Gets an occupancy estimate for the selected city.
     * @param areaId Parking-area identifier.
     * @param time Requested time.
     * @return The estimate, or empty when unavailable.
     */
    [[nodiscard]] std::optional<::OccupancyEstimate> estimateFor(const ::ParkingAreaId& areaId,
                                                                 ::TimePoint time) const override;

    /**
     * @brief Gets an area's daily profile for the selected city.
     * @param areaId Parking-area identifier.
     * @param date A moment in the requested day.
     * @return The profile, or an empty profile when unavailable.
     */
    [[nodiscard]] ::DailyProfile dailyProfile(const ::ParkingAreaId& areaId,
                                              ::TimePoint date) const override;

    /**
     * @brief Requests an update from the selected city API.
     */
    void requestUpdate() override;

    /**
     * @brief Registers for update results from the selected city.
     * @param listener Callback to invoke; empty callbacks are ignored.
     */
    void addUpdateListener(UpdateListener listener) override;

private:
    /**
     * @brief Stores callback state so source callbacks do not capture this facade.
     * @policy The facade owns the state; callbacks temporarily promote weak references during dispatch.
     */
    struct ListenerState;

    /**
     * @brief Gets the API selected at the time of this call.
     * @return The selected API by reference.
     */
    [[nodiscard]] IParkereAPI& active() const;

    /**
     * @brief Forwards a selected city's update to a snapshot of registered listeners.
     * @param weakState Weak reference to callback state.
     * @param city City whose API completed an update.
     * @param status Update result.
     */
    static void dispatchListenerCallbacks(const std::weak_ptr<ListenerState>& weakState,
                                          City city,
                                          const DataStatus& status);

    IParkereAPI& helsinki_;
    IParkereAPI& tampere_;
    std::shared_ptr<ListenerState> listenerState_;
};

} // namespace parkere::backend
