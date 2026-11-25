#pragma once

namespace parkere::math::traffic {

/** Describes the quality status of a traffic measurement. */
enum class DataQuality {
    Ok,
    Imputed,
    Faulty,
    Missing,
    Profile
};

}  // namespace parkere::math::traffic
