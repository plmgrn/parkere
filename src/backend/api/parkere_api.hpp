#pragma once

#include "backend/app/score_level_policy.hpp"
#include "backend/app/occupancy_estimation_service.hpp"
#include "backend/history/i_estimate_history_store.hpp"

#include <mutex>
#include <thread>
#include <vector>

#include "model/IParkereAPI.h"

namespace parkere::backend {

class FintrafficFacilitySource;

/**
 * @brief Real implementation of the UI-facing IParkereAPI.
 *
 * Serves the UI from the history store and topology initialized by the service.
 * It never touches the engine, so UI queries cannot disturb the estimation state.
 */
class ParkereAPI final : public IParkereAPI {
public:
    ParkereAPI(IEstimateHistoryStore& history,
               OccupancyEstimationService& estimationService,
               ScoreLevelPolicy levels,
               FintrafficFacilitySource* facilities = nullptr);
    ~ParkereAPI() override;

    std::vector<::ParkingArea> parkingAreas() const override;
    std::vector<::ParkingFacility> parkingFacilities() const override;
    std::vector<::TrafficStation> trafficStations(::TimePoint time) const override;
    std::optional<::OccupancyEstimate> estimateFor(const std::string& areaId,
                                                   ::TimePoint time) const override;
    ::DailyProfile dailyProfile(const std::string& areaId, ::TimePoint date) const override;
    void requestUpdate() override;
    void addUpdateListener(UpdateListener listener) override;

private:
    void notifyListeners(const DataStatus& status);

    IEstimateHistoryStore& history_;   //read-only use
    OccupancyEstimationService& estimationService_;
    ScoreLevelPolicy levels_;          //score to level conversion
    mutable std::mutex areasMutex_;
    std::vector<ParkingPolygon> loadedPolygons_;
    FintrafficFacilitySource* facilitySource_;
    std::vector<::ParkingFacility> loadedFacilities_;
    std::mutex listenersMutex_;
    std::vector<UpdateListener> listeners_;
    std::mutex updateMutex_;
    std::thread updateThread_;
    bool initialized_{false};
    bool updateInProgress_{false};
};

} // namespace parkere::backend
