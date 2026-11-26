#pragma once

/**
 * @file digitraffic_flow_source.hpp
 * @brief Declares the Digitraffic traffic-flow source.
 */

#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_flow_source.hpp"

namespace parkere::backend {

/**
 * @brief IFlowSource backed by the Digitraffic TMS live data.
 *
 * Verified in the feasibility run:
 *   GET https://tie.digitraffic.fi/api/tms/v1/stations/data  (header "Digitraffic-User: parkere/0.1")
 *   stations[].sensorValues[] with
 *     name  "OHITUKSET_5MIN_KIINTEA_SUUNTA1" or "..._SUUNTA2" (fixed 5 min window, vehicles per hour).
 *           Suffixed "_MS1"/"_MS2" names are used only when the corresponding unsuffixed value is absent.
 *     value rate in kpl/h, timeWindowStart, timeWindowEnd, measuredTime
 *   Use the fixed (KIINTEA) sensors, NOT the sliding (LIUKUVA) ones, so bins align.
 *
 * Live data has no explicit fault flag, so quality is derived (see fetchBin).
 */
class DigitrafficFlowSource final : public IFlowSource {
public:
    /**
     * @brief Creates a source using the supplied HTTP transport.
     * @param http Transport that must outlive this source.
     */
    explicit DigitrafficFlowSource(IHttpClient& http);

    /**
     * @brief Fetches fixed-window flow observations matching a bin.
     * @param bin Requested time bin.
     * @return Matching observations, or an error for invalid response data.
     */
    Result<std::vector<RawFlowObservation>> fetchBin(const TimeBin& bin) override;

private:
    IHttpClient& http_;
};

} // namespace parkere::backend
