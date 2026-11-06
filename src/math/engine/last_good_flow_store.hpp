#pragma once

#include "traffic/flow_observation.hpp"

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace parkere::math::engine {

/** Stores the most recent good observation for each directed sensor. */
class ILastGoodFlowStore {
public:
    using FlowKey = std::pair<std::string, int>;

    /** Supports polymorphic destruction through the interface. */
    virtual ~ILastGoodFlowStore() = default;

    /** Prevents copying an interface value. */
    ILastGoodFlowStore(const ILastGoodFlowStore&) = delete;

    /** Prevents copy assignment of an interface value. */
    ILastGoodFlowStore& operator=(const ILastGoodFlowStore&) = delete;

    /**
     * Finds the most recently stored good observation for a flow.
     * @param key Sensor identifier and direction.
     * @return The stored observation, or no value when none has been recorded.
     */
    [[nodiscard]] virtual std::optional<traffic::FlowObservation> lastGood(
        const FlowKey& key) const = 0;

    /**
     * Records a good observation when it is at least as recent as the stored value.
     * @param observation A good count-based observation.
     */
    virtual void recordGood(const traffic::FlowObservation& observation) = 0;

protected:
    /** Creates a last-good store interface. */
    ILastGoodFlowStore() = default;
};

/** Provides a thread-safe in-memory implementation of the last-good store. */
class InMemoryLastGoodFlowStore final : public ILastGoodFlowStore {
public:
    /**
     * Finds the most recently stored good observation for a flow.
     * @param key Sensor identifier and direction.
     * @return The stored observation, or no value when none has been recorded.
     */
    [[nodiscard]] std::optional<traffic::FlowObservation> lastGood(
        const FlowKey& key) const override;

    /**
     * Records a good observation when it is at least as recent as the stored value.
     * @param observation A good count-based observation.
     */
    void recordGood(const traffic::FlowObservation& observation) override;

private:
    mutable std::mutex mutex_;
    std::map<FlowKey, traffic::FlowObservation> observations_;
};

}  // namespace parkere::math::engine
