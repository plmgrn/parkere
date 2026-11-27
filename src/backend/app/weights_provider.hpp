#pragma once

/**
 * @file weights_provider.hpp
 * @brief Declares cached sensor-to-polygon weight construction.
 */

#include <optional>
#include <string>
#include <vector>

#include "backend/common/parking_types.hpp"
#include "backend/common/result.hpp"
#include "backend/common/traffic_types.hpp"
#include "math/attribution/i_sensor_polygon_mapper.hpp"
#include "math/attribution/sensor_polygon_weights.hpp"

namespace parkere::backend {

using ::parkere::math::attribution::ISensorPolygonMapper;
using ::parkere::math::attribution::SensorPolygonWeights;

/**
 * @brief Builds and caches SensorPolygonWeights.
 *
 * Weights only depend on the topology (sensors and polygons), so they are rebuilt
 * only when that topology changes, never per bin or per UI query.
 */
class WeightsProvider {
public:
    /**
     * @brief Creates a provider using the given mapper.
     * @param mapper Strategy that computes the weights.
     * @policy Borrows the mapper; it must outlive this provider.
     */
    explicit WeightsProvider(ISensorPolygonMapper& mapper);

    /**
     * @brief Gets cached weights or builds them for the supplied topology.
     * @param sensors Directed sensors used by the mapper.
     * @param polygons Parking polygons used by the mapper.
     * @return Cached weights for unchanged inputs, or newly mapped weights.
     */
    Result<SensorPolygonWeights> weightsFor(const std::vector<DirectedSensor>& sensors,
                                            const std::vector<ParkingPolygon>& polygons);

private:
    /**
     * @brief Creates a fingerprint of all mapper inputs.
     * @param sensors Directed sensors, treated as an order-independent set.
     * @param polygons Parking polygons, whose order is significant.
     * @return An exact serialized key for the supplied topology.
     */
    static std::string topologyKey(const std::vector<DirectedSensor>& sensors,
                                   const std::vector<ParkingPolygon>& polygons);

    ISensorPolygonMapper& mapper_;                 //strategy used to build weights
    std::string cachedKey_;                        //fingerprint of the cached topology
    std::optional<SensorPolygonWeights> cached_;   //last successfully built weights
};

} // namespace parkere::backend
