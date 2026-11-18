#pragma once

#include <optional>
#include <string>
#include <vector>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Builds and caches SensorPolygonWeights.
 *
 * Weights only depend on the topology (sensors and polygons), so they are rebuilt
 * only when that topology changes, never per bin or per UI query.
 */
class WeightsProvider {
public:
    /** @param mapper strategy that computes the weights, injected so it can be swapped or faked */
    explicit WeightsProvider(ISensorPolygonMapper& mapper);

    /**
     * @return cached weights if the topology is unchanged, freshly mapped weights otherwise.
     */
    Result<SensorPolygonWeights> weightsFor(const std::vector<DirectedSensor>& sensors,
                                            const std::vector<ParkingPolygon>& polygons);

private:
    /** @brief Cheap fingerprint of the topology used to detect changes. */
    static std::string topologyKey(const std::vector<DirectedSensor>& sensors,
                                   const std::vector<ParkingPolygon>& polygons);

    ISensorPolygonMapper& mapper_;                 //strategy used to build weights
    std::string cachedKey_;                        //fingerprint of the cached topology
    std::optional<SensorPolygonWeights> cached_;   //last successfully built weights
};

} // namespace parkere::backend
