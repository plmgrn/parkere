# Backend (integration) layer between external data and the UI-facing API.
# Dependency rule: backend -> math/domain, never the reverse.

add_library(parkere_backend STATIC
    history/in_memory_estimate_history.cpp
    app/score_level_policy.cpp
    app/estimate_projector.cpp
    app/step_input_assembler.cpp
    app/weights_provider.cpp
    app/occupancy_estimation_service.cpp
    adapters/helsinki_area_names_data.cpp
    adapters/helsinki/helsinki_polygon_source.cpp
    adapters/helsinki/helsinki_traffic_source.cpp
    adapters/fintraffic_facility_source.cpp
    adapters/holiday_day_context_provider.cpp
    ports/i_facility_source.hpp
    api/parkere_api.cpp
    api/city_parkere_api.cpp
    adapters/tampere/tampere_polygon_source.cpp
    adapters/tampere/digitraffic_sensor_catalog.cpp
    adapters/tampere/digitraffic_flow_source.cpp
)

# Backend implementation headers are internal; the application and tests add the source root
# explicitly where they need to compose concrete backend types.
target_include_directories(parkere_backend PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

# std::chrono time zone support needs C++20
target_compile_features(parkere_backend PUBLIC cxx_std_20)

target_link_libraries(parkere_backend
    PRIVATE
        parkere_common
        parkere_vendor_headers
    PUBLIC
        parkere_math
        parkere_domain
        parkere_contract
)
