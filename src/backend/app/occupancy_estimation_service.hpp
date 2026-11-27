#pragma once

/**
 * @file occupancy_estimation_service.hpp
 * @brief Declares the backend service that advances occupancy estimation.
 */

#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "backend/common/parking_types.hpp"
#include "backend/common/result.hpp"
#include "backend/common/time_types.hpp"
#include "backend/common/traffic_types.hpp"
#include "backend/app/estimate_projector.hpp"
#include "backend/app/step_input_assembler.hpp"
#include "backend/app/weights_provider.hpp"
#include "math/engine/engine_config.hpp"
#include "math/engine/engine_state.hpp"

namespace parkere::math::engine {
class EstimationEngine;
}

namespace parkere::backend {

class IEstimateHistoryStore;
class IClock;
class IDayContextProvider;
class IFlowSource;
class IPolygonSource;
class ISensorCatalog;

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

/**
 * @brief The collaborators of the service, grouped to keep the constructor readable.
 * @policy Holds non-owning references; each port must outlive the service.
 */
struct EstimationPorts {
    IPolygonSource& polygons;
    ISensorCatalog& sensors;
    IFlowSource& flows;
    IDayContextProvider& dayContext;
    IClock& clock;
};

/**
 * @brief Application service that advances the estimation engine bin by bin.
 *
 * SINGLE WRITER: the engine state is owned here and mutated only by onTick().
 * Call initialize() and onTick() from one worker thread, never from the UI thread.
 * Topology and status accessors return synchronized copies. Estimate readers use
 * IEstimateHistoryStore rather than accessing the engine state.
 * @policy The service uniquely owns its engine and mutable estimation state.
 * @policy Borrows the ports and history store; they must outlive the service.
 */
class OccupancyEstimationService {
public:
    /**
     * @brief Creates a service with its ports and collaborators.
     * @param ports Data sources and clock used by the service.
     * @param weights Provider that builds and caches sensor-to-polygon weights.
     * @param assembler Builds the engine input for each bin.
     * @param projector Converts engine output to history snapshots.
     * @param history Thread-safe history store written by this service.
     * @param engineConfig Configuration for the estimation engine.
     */
    OccupancyEstimationService(EstimationPorts ports,
                               WeightsProvider weights,
                               StepInputAssembler assembler,
                               EstimateProjector projector,
                               IEstimateHistoryStore& history,
                               ::parkere::math::engine::EngineConfig engineConfig);

    /** @brief Destroys the service and its owned engine. */
    ~OccupancyEstimationService();

    OccupancyEstimationService(const OccupancyEstimationService&) = delete;
    OccupancyEstimationService& operator=(const OccupancyEstimationService&) = delete;
    OccupancyEstimationService(OccupancyEstimationService&&) = delete;
    OccupancyEstimationService& operator=(OccupancyEstimationService&&) = delete;

    /**
     * @brief Loads polygons and sensors, builds the weights and the engine.
     * @return Success, or the first source, configuration, or engine error.
     * @note Must succeed before onTick(). A failed reload preserves the last working topology.
     */
    Status initialize();

    /**
     * @brief Processes every complete bin that was not processed yet (normally exactly one).
     * @return Success, or an error that prevented a bin from being processed.
     * @note The first call processes only the newest complete bin; later calls fill any gap.
     * A failed live-flow fetch still processes the bin with empty flows and records the error.
     */
    Status onTick();

    /**
     * @brief Gets a snapshot of the current health information.
     * @return A copy of the service status.
     */
    ServiceStatus status() const;

    /**
     * @brief Gets the parking polygons loaded by initialize().
     * @return A synchronized copy of the current polygons.
     */
    std::vector<ParkingPolygon> polygons() const;

    /**
     * @brief Gets the source area metadata loaded by initialize().
     * @return A synchronized copy of the current area metadata.
     */
    std::vector<ParkingAreaData> areas() const;

    /**
     * @brief Gets the directed sensors loaded by initialize().
     * @return A synchronized copy of the current sensors.
     */
    std::vector<DirectedSensor> sensors() const;

private:
    /**
     * @brief Finds the newest bin that is fully in the past.
     * @param now Current time used to determine the latest complete bin.
     * @return The newest complete bin.
     */
    TimeBin latestCompleteBin(TimePoint now) const;

    EstimationPorts ports_;
    WeightsProvider weights_;
    StepInputAssembler assembler_;
    EstimateProjector projector_;
    IEstimateHistoryStore& history_;
    ::parkere::math::engine::EngineConfig engineConfig_;

    std::vector<ParkingAreaData> areas_;
    std::vector<ParkingPolygon> polygons_;        //topology kept for capacity lookup during projection
    std::vector<DirectedSensor> sensors_;         //station metadata for history/API reads
    std::unique_ptr<::parkere::math::engine::EstimationEngine> engine_; //built in initialize(), empty before that
    std::optional<::parkere::math::engine::EngineState> state_; //carried from step to step, owned by this class only
    ServiceStatus status_;
    mutable std::mutex mutex_;                    //guards service state and topology snapshots
};

} // namespace parkere::backend
