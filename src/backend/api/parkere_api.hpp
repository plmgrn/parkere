#pragma once

/**
 * @file parkere_api.hpp
 * @brief Declares the real UI-facing parking API implementation.
 */

#include "backend/app/score_level_policy.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/history/i_estimate_history_store.hpp"
#include "backend/ports/i_facility_source.hpp"
#include "common/logger.hpp"

#include <mutex>
#include <thread>
#include <vector>

#include "contract/IParkereAPI.h"

namespace parkere::backend {

/**
 * @brief Serves the UI from estimate history and initialized topology.
 * @policy Borrows history, service, logger, and optional facility source; all
 * must outlive the API. The API owns its update worker and joins it on destruction.
 */
class ParkereAPI final : public IParkereAPI {
public:
    /**
     * @brief Creates the API with its data providers.
     * @param history Read-only estimate history.
     * @param estimationService Service that initializes and advances estimates.
     * @param levels Policy mapping backend scores to UI occupancy levels.
     * @param logger Thread-safe application logger.
     * @param facilities Optional facility source, which must outlive this API.
     */
    ParkereAPI(IEstimateHistoryStore& history,
               OccupancyEstimationService& estimationService,
               ScoreLevelPolicy levels,
               ::parkere::common::ILogger& logger,
               IFacilitySource* facilities = nullptr);

    /**
     * @brief Joins the update worker before destroying the API.
     */
    ~ParkereAPI() override;

    ParkereAPI(const ParkereAPI&) = delete;
    ParkereAPI& operator=(const ParkereAPI&) = delete;
    ParkereAPI(ParkereAPI&&) = delete;
    ParkereAPI& operator=(ParkereAPI&&) = delete;

    /**
     * @brief Gets all loaded parking areas.
     * @return A copy of the loaded areas.
     */
    [[nodiscard]] std::vector<::ParkingArea> parkingAreas() const override;

    /**
     * @brief Gets the latest loaded parking facilities.
     * @return A copy of the loaded facilities.
     */
    [[nodiscard]] std::vector<::ParkingFacility> parkingFacilities() const override;

    /**
     * @brief Gets traffic stations and their volumes at a time.
     * @param time Requested time.
     * @return The matching traffic stations.
     */
    [[nodiscard]] std::vector<::TrafficStation> trafficStations(::TimePoint time) const override;

    /**
     * @brief Gets an area's occupancy estimate at a time.
     * @param areaId Parking-area identifier.
     * @param time Requested time.
     * @return The estimate, or empty when unavailable.
     */
    [[nodiscard]] std::optional<::OccupancyEstimate> estimateFor(const ::ParkingAreaId& areaId,
                                                                 ::TimePoint time) const override;

    /**
     * @brief Gets hourly profile data for a local calendar day.
     * @param areaId Parking-area identifier.
     * @param date A moment in the requested local day.
     * @return Available hourly points for the area.
     * @note Snapshot values are duration-weighted by their local-time midpoint.
     * Repeated daylight-saving hours share one hour value; precipitation is zero
     * until a weather source is connected.
     * @policy Daily boundaries and hour grouping use the process-local calendar.
     * @unverified Precipitation remains a zero placeholder because no weather source is connected.
     */
    [[nodiscard]] ::DailyProfile dailyProfile(const ::ParkingAreaId& areaId,
                                              ::TimePoint date) const override;

    /**
     * @brief Starts an asynchronous update unless one is already in progress.
     */
    void requestUpdate() override;

    /**
     * @brief Registers for update results.
     * @param listener Callback invoked on the update-completion thread; empty
     * callbacks are ignored.
     */
    void addUpdateListener(UpdateListener listener) override;

private:
    /**
     * @brief Notifies a snapshot of registered listeners.
     * @param status Result of the update.
     * @note Callback exceptions are logged and do not prevent other callbacks.
     */
    void notifyListeners(const DataStatus& status);

    IEstimateHistoryStore& history_;   //read-only use
    OccupancyEstimationService& estimationService_;
    ScoreLevelPolicy levels_;          //score to level conversion
    /** @brief Injected application logger, which outlives this API. */
    ::parkere::common::ILogger& logger_;
    mutable std::mutex areasMutex_;
    std::vector<ParkingAreaData> loadedAreas_;
    IFacilitySource* facilitySource_;
    std::vector<::ParkingFacility> loadedFacilities_;
    std::mutex listenersMutex_;
    std::vector<UpdateListener> listeners_;
    std::mutex updateMutex_;
    std::thread updateThread_;
    bool initialized_{false};
    bool updateInProgress_{false};
};

} // namespace parkere::backend
