#pragma once

#include <optional>
#include <string>

namespace parkere::parking {

/** 
 * @short Carries facility metadata associated with a parking polygon. 
 * @todo This will be the mapping of parking hall -> capacity
 * @note Currently a simple struct for math
*/
struct FacilityRef {
    std::string name;
    std::optional<double> capacity;
};

}  // namespace parkere::parking
