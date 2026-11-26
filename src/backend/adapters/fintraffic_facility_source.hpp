#pragma once

/**
 * @file fintraffic_facility_source.hpp
 * @brief Declares the Fintraffic parking-facility source.
 */

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_facility_source.hpp"

#include <vector>

namespace parkere::backend {

/**
 * @brief IFacilitySource backed by Fintraffic's hubs, facilities, and utilization endpoints.
 */
class FintrafficFacilitySource final : public IFacilitySource {
public:
    /** @brief Cities supported by the source. */
    enum class City { Helsinki, Tampere };

    /**
     * @brief Creates a source for one city.
     * @param http HTTP transport that must outlive this source.
     * @param city City whose facilities are selected.
     */
    explicit FintrafficFacilitySource(IHttpClient& http, City city = City::Helsinki)
        : http_(http), city_(city) {}

    /**
     * @brief Fetches facilities for the configured city.
     * @return The facilities, or an error when the response is invalid.
     */
    Result<std::vector<parkere::parking::ParkingFacilityData>> fetchFacilities() override;

    /**
     * @brief Fetches Helsinki facilities regardless of the configured city.
     * @return Helsinki facilities, or an error when the response is invalid.
     */
    Result<std::vector<parkere::parking::ParkingFacilityData>> fetchHelsinkiFacilities() {
        return fetchFacilities(City::Helsinki);
    }

private:
    /**
     * @brief Fetches facilities for a specified city.
     * @param city City whose facilities are selected.
     * @return The facilities, or an error when the response is invalid.
     */
    Result<std::vector<parkere::parking::ParkingFacilityData>> fetchFacilities(City city);

    IHttpClient& http_;
    City city_;
};

} // namespace parkere::backend
