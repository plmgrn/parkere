#pragma once

/**
 * @file existing_types.hpp
 * @brief Access point for the broader domain and math types used by backend implementations.
 *
 * Backend ports include focused type headers instead of this full integration header.
 * Backend implementation files can use it when they need several domain and math types.
 *
 */

#include <string>

//domain types shared by the math library and the UI
#include "domain/geo/geo_point.hpp"

//math library types that the backend hands over or receives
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

#include "backend/common/parking_types.hpp"
#include "backend/common/result.hpp"
#include "backend/common/time_types.hpp"
#include "backend/common/traffic_types.hpp"

namespace parkere::backend {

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

using PolygonId = std::string;

} // namespace parkere::backend
