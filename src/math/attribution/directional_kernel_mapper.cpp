#include "attribution/directional_kernel_mapper.hpp"

namespace parkere::math::attribution {

DirectionalKernelMapper::DirectionalKernelMapper(DirectionalKernelConfig config)
    : config_(config) {}

common::Result<SensorPolygonWeights> DirectionalKernelMapper::build(
    std::span<const traffic::DirectedSensor> sensors,
    std::span<const parkere::parking::ParkingPolygon> polygons) const {
        (void)sensors;
        (void)polygons;
        (void)config_;
        // TODO: Validate config and calculate normalized directional kernel weights.
        return common::Error{
            common::Error::Code::NotImplemented,
            "not implemented"};
    }

}  // namespace parkere::math::attribution
