#pragma once

/**
 * @file digitraffic_sensor_catalog.hpp
 * @brief Declares the Digitraffic traffic-sensor catalog.
 */

#include <array>
#include <vector>

#include "backend/ports/i_http_client.hpp"
#include "backend/ports/i_sensor_catalog.hpp"

namespace parkere::backend {

/**
 * @brief ISensorCatalog backed by the Digitraffic TMS API.
 *
 * Verified in the feasibility run (all calls need the header "Digitraffic-User: parkere/0.1"):
 *   GET https://tie.digitraffic.fi/api/tms/v1/stations
 *       GeoJSON FeatureCollection, properties.id, properties.tmsNumber, properties.name,
 *       properties.collectionStatus, geometry.coordinates = [lon, lat, elevation]
 *   GET https://tie.digitraffic.fi/api/tms/v1/stations/sensor-constants
 *       stations[].id and stations[].sensorConstantValues[] {name, value}
 *       "Tien_suunta" is the road direction in degrees, may be missing for some stations
 */
class DigitrafficSensorCatalog final : public ISensorCatalog {
public:
    /**
     * @brief Creates a catalog limited to a bounding box and distance.
     * @param http transport
     * @param bboxLonLat {minLon, minLat, maxLon, maxLat}
     * @param maxDistanceKm stations farther than this from the bbox are ignored (cordon candidates)
     */
    DigitrafficSensorCatalog(IHttpClient& http, std::array<double, 4> bboxLonLat, double maxDistanceKm);

    /**
     * @brief Fetches nearby gathering stations and their directed sensors.
     * @return Directed sensors, or an error for invalid parameters or response data.
     */
    Result<std::vector<DirectedSensor>> fetchSensors() override;

private:
    IHttpClient& http_;
    std::array<double, 4> bbox_;
    double maxDistanceKm_;
};

} // namespace parkere::backend
