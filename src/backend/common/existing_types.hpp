#pragma once

/**
 * @file existing_types.hpp
 * @brief Single access point from the backend layer to the existing domain and math types.
 *
 * Every backend file includes THIS header instead of reaching into domain/ or math/.
 * If a path or namespace of an existing type changes, this is the only file to touch.
 *
 */

#include <chrono>
#include <cstdint>
#include <string>

//domain types shared by the math library and the UI
#include "domain/geo/geo_point.hpp"
#include "domain/parking/parking_polygon.hpp"

//math library types that the backend hands over or receives
#include "math/traffic/directed_sensor.hpp"
#include "math/traffic/raw_flow_observation.hpp"
#include "math/timebase/time_bin.hpp"
#include "math/engine/step_input.hpp"
#include "math/engine/step_result.hpp"
#include "math/engine/engine_state.hpp"
#include "math/engine/engine_config.hpp"
#include "math/engine/estimation_engine.hpp"
#include "math/engine/last_good_flow_store.hpp"
#include "math/estimation/polygon_estimate.hpp"
#include "math/estimation/accumulating_estimator.hpp"
#include "math/attribution/sensor_polygon_weights.hpp"
#include "math/attribution/i_sensor_polygon_mapper.hpp"
#include "math/attribution/directional_kernel_mapper.hpp"
#include "math/traffic/rate_to_count_normalizer.hpp"
#include "math/baseline/baseline_table.hpp"
#include "math/baseline/profile_baseline_model.hpp"
#include "math/baseline/resident_change.hpp"

#include "math/timebase/day_type.hpp"
#include "math/common/result.hpp"

namespace parkere::backend {

//time base used everywhere in the backend, UTC seconds like TimeBin
using TimePoint = std::chrono::sys_seconds;

using ParkingPolygon       = ::parkere::parking::ParkingPolygon;
using DirectedSensor       = ::parkere::math::traffic::DirectedSensor;
using RawFlowObservation   = ::parkere::math::traffic::RawFlowObservation;
using TimeBin              = ::parkere::math::timebase::TimeBin;
using DayType              = ::parkere::math::timebase::DayType;
using StepInput            = ::parkere::math::engine::StepInput;
using StepResult           = ::parkere::math::engine::StepResult;
using EngineState          = ::parkere::math::engine::EngineState;
using EngineConfig         = ::parkere::math::engine::EngineConfig;
using EstimationEngine     = ::parkere::math::engine::EstimationEngine;
using InMemoryLastGoodFlowStore = ::parkere::math::engine::InMemoryLastGoodFlowStore;
using PolygonEstimate      = ::parkere::math::estimation::PolygonEstimate;
using AccumulatingEstimator = ::parkere::math::estimation::AccumulatingEstimator;
using SensorPolygonWeights = ::parkere::math::attribution::SensorPolygonWeights;
using ISensorPolygonMapper = ::parkere::math::attribution::ISensorPolygonMapper;
using DirectionalKernelMapper = ::parkere::math::attribution::DirectionalKernelMapper;
using RateToCountNormalizer = ::parkere::math::traffic::RateToCountNormalizer;
using BaselineTable = ::parkere::math::baseline::BaselineTable;
using ProfileBaselineModel = ::parkere::math::baseline::ProfileBaselineModel;
using BaselineInterpolation = ::parkere::math::baseline::Interpolation;
using ResidentChange = ::parkere::math::baseline::ResidentChange;
using Error                = ::parkere::math::common::Error;

//success-or-error carrier of the math library, reused so the whole app has one error style
template <class T>
using Result = ::parkere::math::common::Result<T>;

using PolygonId = std::string;

} // namespace parkere::backend
