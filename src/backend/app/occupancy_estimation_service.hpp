#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "backend/app/estimate_projector.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "backend/history/i_estimate_history_store.hpp"
#include "backend/historical/historical_traffic_bin.hpp"
#include "backend/ports/i_clock.hpp"
#include "backend/ports/i_day_context_provider.hpp"
#include "backend/ports/i_flow_source.hpp"
#include "backend/ports/i_polygon_source.hpp"
#include "backend/ports/i_sensor_catalog.hpp"

namespace parkere::backend {

/** @brief Success is represented by a value-less Result; failures carry an Error. */
using Status = Result<void>;

/** @brief Health of the service, meant to feed the UI's StatusModel. */
struct ServiceStatus {
    std::optional<TimeBin> lastProcessedBin;   //newest bin that was stepped successfully
    std::optional<std::string> lastError;      //message of the latest failure, empty if none
    std::size_t consecutiveFailures{0};        //resets to 0 after a success
    std::size_t localFreshTrafficReadings{0};
    std::size_t areasUsingFreshTraffic{0};
    std::size_t areasWithScores{0};
    std::size_t totalAreas{0};
};

/** @brief The collaborators of the service, grouped to keep the constructor readable. */
struct EstimationPorts {
    IPolygonSource& polygons;
    ISensorCatalog& sensors;
    IFlowSource& flows;
    IDayContextProvider& dayContext;
    IClock& clock;
    IHistoricalTrafficSource& historicalTraffic;
};

/**
 * @brief Application service that advances the estimation engine bin by bin.
 *
 * SINGLE WRITER: the engine state is owned here and mutated only by onTick().
 * Call initialize() and onTick() from one worker thread, never from the UI thread.
 * Readers use IEstimateHistoryStore, they never touch this class.
 */
class OccupancyEstimationService {
public:
    OccupancyEstimationService(EstimationPorts ports,
                               WeightsProvider weights,
                               StepInputAssembler assembler,
                               EstimateProjector projector,
                               IEstimateHistoryStore& history,
                               EngineConfig engineConfig);

    ~OccupancyEstimationService();

    /**
     * @brief Loads polygons and sensors, builds the weights and the engine.
     * Must succeed once before onTick() does anything. Safe to call again to reload the topology.
     */
    Status initialize();

    /**
     * @brief Processes every complete bin that was not processed yet (normally exactly one).
     * Idempotent: calling it twice inside the same bin does nothing the second time.
     */
    Status onTick();

    /** Retrieves source profiles; historical engine replay is not implemented yet. */
    Result<std::vector<HistoricalTrafficProfile>> historicalTraffic(
        int year, int localMinute, HistoricalYearPolicy policy) const;

    Result<HistoricalTrafficBin> historicalTrafficForBin(
        TimeBin bin, HistoricalYearPolicy policy) const;

    /** @return a copy of the current health information. */
    ServiceStatus status() const;

    /** @return the topology loaded by initialize(). */
    const std::vector<ParkingPolygon>& polygons() const;

    /** @return the directed sensors loaded by initialize(). */
    const std::vector<DirectedSensor>& sensors() const;

private:
    /** @return the newest bin that is fully in the past at the given time. */
    TimeBin latestCompleteBin(TimePoint now) const;

    EstimationPorts ports_;
    WeightsProvider weights_;
    StepInputAssembler assembler_;
    EstimateProjector projector_;
    IEstimateHistoryStore& history_;
    EngineConfig engineConfig_;

    std::vector<ParkingPolygon> polygons_;        //topology kept for capacity lookup during projection
    std::vector<DirectedSensor> sensors_;         //station metadata for history/API reads
    std::unique_ptr<EstimationEngine> engine_;    //built in initialize(), empty before that
    std::optional<EngineState> state_;            //carried from step to step, owned by this class only
    ServiceStatus status_;
};

} // namespace parkere::backend
