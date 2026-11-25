#pragma once

#include "backend/ports/i_flow_source.hpp"
#include "backend/ports/i_sensor_catalog.hpp"

class DemoTrafficSource final : public parkere::backend::ISensorCatalog,
                                public parkere::backend::IFlowSource {
public:
    explicit DemoTrafficSource(parkere::backend::ISensorCatalog& catalog);

    parkere::backend::Result<std::vector<parkere::backend::DirectedSensor>> fetchSensors() override;
    parkere::backend::Result<std::vector<parkere::backend::RawFlowObservation>>
    fetchBin(const parkere::backend::TimeBin& bin) override;

private:
    parkere::backend::ISensorCatalog& catalog_;
    std::vector<parkere::backend::DirectedSensor> sensors_;
};
