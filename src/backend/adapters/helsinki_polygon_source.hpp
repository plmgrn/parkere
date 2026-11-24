#pragma once

#include <string>
#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_polygon_source.hpp"

namespace parkere::backend {

    class HelsinkiPolygonSource final : public IPolygonSource {
    public:
        explicit HelsinkiPolygonSource(IHttpClient& http);

        Result<std::vector<ParkingPolygon>> fetchPolygons() override;

    private:
        IHttpClient& http_;
    }; 

} // namespace parkere::backend