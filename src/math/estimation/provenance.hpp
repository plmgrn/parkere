#pragma once

#include <cstddef>
#include <string>

namespace parkere::math::estimation {

/** Records which input sensors and attribution method informed an estimate. */
struct Provenance {
    std::size_t sensorsUsed;
    double imputedShare;
    std::string mapperName;
    double profileShare{0.0};
};

}  // namespace parkere::math::estimation
