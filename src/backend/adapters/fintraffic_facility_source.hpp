#pragma once

#include "backend/ports/i_http_client.hpp"
#include "model/ParkingFacility.h"

#include <vector>

namespace parkere::backend {

class FintrafficFacilitySource {
public:
    enum class City { Helsinki, Tampere };

    explicit FintrafficFacilitySource(IHttpClient& http, City city = City::Helsinki)
        : http_(http), city_(city) {}
    Result<std::vector<::ParkingFacility>> fetchFacilities();
    Result<std::vector<::ParkingFacility>> fetchHelsinkiFacilities() {
        return fetchFacilities(City::Helsinki);
    }

private:
    Result<std::vector<::ParkingFacility>> fetchFacilities(City city);

    IHttpClient& http_;
    City city_;
};

} // namespace parkere::backend
