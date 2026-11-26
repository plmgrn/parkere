#pragma once

/**
 * @file data_sources.hpp
 * @brief Defines fixed source URLs used by backend adapters.
 */

#include <string>

namespace parkere::backend {
    const std::string TRAFFIC_DATA_ROUTE = "demo";
    const std::string HEL_PARKING_DATA_SOURCE =
        "https://kartta.hel.fi/ws/geoserver/avoindata/wfs?service=WFS&version=2.0.0"
        "&request=GetFeature&typeNames=avoindata%3APysakointipaikat_alue"
        "&outputFormat=application%2Fjson&srsName=EPSG%3A4326&sortBy=id&count=1000";
}
