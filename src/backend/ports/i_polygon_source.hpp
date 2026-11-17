#pragma once

#include <vector>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

/**
 * @brief Provides the parking polygons that estimates are produced for.
 *
 * Static data, changes rarely. Implementations may cache.
 */
class IPolygonSource {
public:
    virtual ~IPolygonSource() = default;

    /** @return all usable parking polygons of the area of interest, already normalized to lon/lat. */
    virtual Result<std::vector<ParkingPolygon>> fetchPolygons() = 0;
};

} // namespace parkere::backend
