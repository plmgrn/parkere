# Backend (integration) layer between external data and the UI-facing API.
# Dependency rule: backend -> math/domain, never the reverse.

add_library(parkere_backend STATIC
    history/in_memory_estimate_history.cpp
    historical/historical_traffic_source.hpp
    historical/historical_traffic_bin.hpp
    historical/historical_traffic_bin.cpp
    historical/historical_replay.hpp
    historical/historical_replay.cpp
    historical/historical_estimator.hpp
    historical/historical_estimator.cpp
    historical/helsinki_csv_traffic_source.hpp
    historical/helsinki_csv_traffic_source.cpp
    app/score_level_policy.cpp
    app/estimate_projector.cpp
    app/estimation_engine_factory.cpp
    app/step_input_assembler.cpp
    app/weights_provider.cpp
    app/occupancy_estimation_service.cpp
    adapters/helsinki_polygon_source.cpp
    adapters/helsinki_traffic_source.cpp
    adapters/tampere/digitraffic_sensor_catalog.cpp
    adapters/tampere/digitraffic_flow_source.cpp
    adapters/holiday_day_context_provider.cpp
    api/parkere_api.cpp
    api/city_parkere_api.cpp
    adapters/tampere/tampere_polygon_source.cpp
    adapters/tampere/digitraffic_sensor_catalog.cpp
    adapters/tampere/digitraffic_flow_source.cpp
)

# src/ root as include dir so both "backend/..." and "domain/..." includes resolve
target_include_directories(parkere_backend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

# std::chrono time zone support needs C++20
target_compile_features(parkere_backend PUBLIC cxx_std_20)

target_link_libraries(parkere_backend PUBLIC parkere_math)
