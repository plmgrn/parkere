#pragma once

/**
 * @file last_good_flow_store.hpp
 * @brief Declares the last-good-flow store interface and in-memory implementation.
 */

#include "attribution/sensor_polygon_weights.hpp"
#include "../traffic/flow_observation.hpp"

#include <map>
#include <mutex>
#include <optional>

namespace parkere::math::engine {

/**
 * @brief Defines storage operations for the most recent good observation per directed sensor.
 */
class ILastGoodFlowStore {
public:
    /**
     * @brief Identifies a sensor and direction using the shared attribution key type.
     * @policy Reuses SensorPolygonWeights::SensorKey instead of defining another key.
     */
    using FlowKey = attribution::SensorPolygonWeights::SensorKey;

    /** @brief Enables destruction through the store interface. */
    virtual ~ILastGoodFlowStore() = default;

    /** @brief Prevents copying an interface value. */
    ILastGoodFlowStore(const ILastGoodFlowStore&) = delete;

    /** @brief Prevents copy assignment of an interface value. */
    ILastGoodFlowStore& operator=(const ILastGoodFlowStore&) = delete;
    ILastGoodFlowStore(ILastGoodFlowStore&&) = delete;
    ILastGoodFlowStore& operator=(ILastGoodFlowStore&&) = delete;

    /**
     * @brief Finds the most recently stored good observation for a flow.
     * @param key Sensor identifier and direction.
     * @return The stored observation, or no value when none has been recorded.
     */
    [[nodiscard]] virtual std::optional<traffic::FlowObservation> lastGood(
        const FlowKey& key) const = 0;

    /**
     * @brief Records an observation when it is at least as recent as the stored value.
     * @param observation A good count-based observation.
     */
    virtual void recordGood(const traffic::FlowObservation& observation) = 0;

protected:
    /** @brief Creates a last-good-flow store interface. */
    ILastGoodFlowStore() = default;
};

/**
 * @brief Provides a thread-safe in-memory implementation of the last-good store.
 */
class InMemoryLastGoodFlowStore final : public ILastGoodFlowStore {
public:
    /**
     * @brief Finds the most recently stored good observation for a flow.
     * @param key Sensor identifier and direction.
     * @return The stored observation, or no value when none has been recorded.
     */
    [[nodiscard]] std::optional<traffic::FlowObservation> lastGood(
        const FlowKey& key) const override;

    /**
     * @brief Records an observation when it is at least as recent as the stored value.
     * @param observation A good count-based observation.
     */
    void recordGood(const traffic::FlowObservation& observation) override;

private:
    /** @brief Protects the observation map for concurrent reads and writes. */
    mutable std::mutex mutex_;
    /** @brief Most recent stored good observation for each directed sensor. */
    std::map<FlowKey, traffic::FlowObservation> observations_;
};

}  // namespace parkere::math::engine
