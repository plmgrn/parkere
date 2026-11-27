#pragma once

#include <string>
#include <unordered_map>

namespace parkere::backend {

/** Parking-area display names keyed by area id. */
using AreaNameTable = std::unordered_map<std::string, std::string>;

/**
 * @brief Street-address names for Helsinki parking areas, keyed by area id.
 *
 * The generator reverse geocodes WFS area centroids and keys names by WFS
 * feature id. The checked-in table still uses Parkkiopas ids and must be
 * regenerated before it can name WFS areas.
 */
const AreaNameTable& helsinkiAreaNames();

} // namespace parkere::backend
