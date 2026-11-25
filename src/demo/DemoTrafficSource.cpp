#include "demo/DemoTrafficSource.h"

#include <chrono>

namespace {
constexpr double kDirectionOneVehiclesPerHour = 600000.0;
constexpr double kDirectionTwoVehiclesPerHour = 100000.0;
}

DemoTrafficSource::DemoTrafficSource(parkere::backend::ISensorCatalog& catalog)
    : catalog_(catalog) {}

parkere::backend::Result<std::vector<parkere::backend::DirectedSensor>>
DemoTrafficSource::fetchSensors() {
    const auto result = catalog_.fetchSensors();
    if (!result.ok())
        return *result.error();
    if (result.value()->empty()) {
        return parkere::backend::Error{
            parkere::backend::Error::Code::MissingData, "Demo traffic needs sensor metadata"};
    }
    sensors_ = *result.value();
    return sensors_;
}

parkere::backend::Result<std::vector<parkere::backend::RawFlowObservation>>
DemoTrafficSource::fetchBin(const parkere::backend::TimeBin& bin) {
    if (sensors_.empty()) {
        return parkere::backend::Error{
            parkere::backend::Error::Code::MissingData, "Demo traffic sensors are not loaded"};
    }
    if (bin.length <= std::chrono::seconds::zero()) {
        return parkere::backend::Error{
            parkere::backend::Error::Code::InvalidArgument, "Traffic bin length must be positive"};
    }

    std::vector<parkere::backend::RawFlowObservation> observations;
    observations.reserve(sensors_.size());
    for (const auto& sensor : sensors_) {
        if (sensor.direction != 1 && sensor.direction != 2) {
            return parkere::backend::Error{
                parkere::backend::Error::Code::InvalidArgument,
                "Demo traffic supports sensor directions 1 and 2"};
        }
        const double rate = sensor.direction == 1
            ? kDirectionOneVehiclesPerHour : kDirectionTwoVehiclesPerHour;
        observations.push_back({
            sensor.id, sensor.direction, bin,
            parkere::math::common::RateVehPerHour{rate},
            parkere::math::traffic::DataQuality::Ok});
    }
    return observations;
}
