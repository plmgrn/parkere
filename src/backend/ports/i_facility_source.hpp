#pragma once

/**
 * @file i_facility_source.hpp
 * @brief Declares the backend parking-facility source interface.
 */

#include <vector>

#include "backend/common/result.hpp"
#include "domain/parking/parking_facility_data.hpp"

namespace parkere::backend {

/**
 * @brief Provides parking-facility data and the latest reported availability.
 */
class IFacilitySource {
public:
    IFacilitySource() = default;
    IFacilitySource(const IFacilitySource&) = default;
    IFacilitySource& operator=(const IFacilitySource&) = default;
    IFacilitySource(IFacilitySource&&) = default;
    IFacilitySource& operator=(IFacilitySource&&) = default;

    /** @brief Destroys the facility-source interface. */
    virtual ~IFacilitySource() = default;

    /**
     * @brief Fetches facilities for the source's configured city.
     * @return The facilities, or an error when the source response is invalid.
     */
    virtual Result<std::vector<parkere::parking::ParkingFacilityData>> fetchFacilities() = 0;
};

} // namespace parkere::backend
