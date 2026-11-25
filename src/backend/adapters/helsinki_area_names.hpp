#pragma once

#include <string>
#include <unordered_map>

namespace parkere::backend {

/** Parking-area display names keyed by area id. */
using AreaNameTable = std::unordered_map<std::string, std::string>;

/**
 * @brief Street-address names for Helsinki parking areas, keyed by Parkkiopas id.
 *
 * The Parkkiopas API provides no names, so the table is generated offline by
 * scripts/python_scripts/generate_helsinki_area_names.py (reverse geocoding of
 * each area's centroid) into helsinki_area_names_data.cpp.
 */
const AreaNameTable& helsinkiAreaNames();

} // namespace parkere::backend
