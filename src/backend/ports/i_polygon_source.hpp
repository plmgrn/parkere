#pragma once

/**
 * @file i_polygon_source.hpp
 * @brief Declares the backend parking-polygon source interface.
 */

#include <vector>

#include "backend/common/parking_types.hpp"
#include "backend/common/result.hpp"

namespace parkere::backend {

/**
 * @brief Provides the parking polygons that estimates are produced for.
 *
 * Static data, changes rarely. Implementations may cache.
 */
class IPolygonSource {
public:
    /** @brief Destroys the polygon-source interface. */
    virtual ~IPolygonSource() = default;

    /**
     * @brief Fetches the usable parking polygons.
     * @return Polygons in the area of interest, normalized to longitude and latitude.
     */
    virtual Result<std::vector<ParkingPolygon>> fetchPolygons() = 0;
};

} // namespace parkere::backend
