/**
 * @file last_good_flow_store.cpp
 * @brief Implements thread-safe in-memory last-good flow storage.
 */

#include "engine/last_good_flow_store.hpp"

namespace parkere::math::engine {

/**
 * @brief Returns a copy of the stored last-good observation for the requested flow.
 * @param key Sensor identifier and direction.
 * @return The stored observation, or no value when none has been recorded.
 */
std::optional<traffic::FlowObservation> InMemoryLastGoodFlowStore::lastGood(
    const FlowKey& key) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto found = observations_.find(key);
    if (found == observations_.end()) {
        return std::nullopt;
    }

    return found->second;
}

/**
 * @brief Stores a good observation unless a newer one is already present.
 * @param observation A good count-based observation.
 */
void InMemoryLastGoodFlowStore::recordGood(
    const traffic::FlowObservation& observation) {
    const FlowKey key{observation.sensorId, observation.direction};
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto found = observations_.find(key);
    if (found == observations_.end()
        || found->second.bin.start <= observation.bin.start) {
        observations_.insert_or_assign(key, observation);
    }
}

}  // namespace parkere::math::engine
