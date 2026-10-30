#pragma once

#include <optional>
#include <string>

namespace parkere::parking {

/** Carries facility metadata associated with a parking polygon. */
struct FacilityRef {
    std::string name;
    std::optional<double> capacity;
};

}  // namespace parkere::parking
