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
 * feature id. Regenerate the table when the source features or their names
 * change; unmatched features fall back to their WFS id.
 */
const AreaNameTable& helsinkiAreaNames();

} // namespace parkere::backend
