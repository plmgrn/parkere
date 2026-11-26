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
 * @brief Provides parking-area data for the polygons estimates are produced for.
 *
 * Static data, changes rarely. Implementations may cache.
 */
class IPolygonSource {
public:
    IPolygonSource() = default;
    IPolygonSource(const IPolygonSource&) = default;
    IPolygonSource& operator=(const IPolygonSource&) = default;
    IPolygonSource(IPolygonSource&&) = default;
    IPolygonSource& operator=(IPolygonSource&&) = default;

    /** @brief Destroys the polygon-source interface. */
    virtual ~IPolygonSource() = default;

    /**
     * @brief Fetches usable parking-area data.
     * @return Areas in the area of interest, with geometry normalized to longitude and latitude.
     */
    virtual Result<std::vector<ParkingAreaData>> fetchAreas() = 0;
};

} // namespace parkere::backend
