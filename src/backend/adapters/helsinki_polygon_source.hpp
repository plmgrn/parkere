#pragma once

#include <vector>

#include "backend/adapters/helsinki_area_names.hpp"
#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_polygon_source.hpp"

namespace parkere::backend {

    class HelsinkiPolygonSource final : public IPolygonSource {
    public:
        /**
         * @param names display names keyed by area id; areas missing from the
         *        table get a generated fallback name. Must outlive this object.
         */
        explicit HelsinkiPolygonSource(IHttpClient& http,
                                       const AreaNameTable& names = helsinkiAreaNames());

        Result<std::vector<ParkingPolygon>> fetchPolygons() override;

    private:
        IHttpClient& http_;
        const AreaNameTable& names_;
    };

} // namespace parkere::backend