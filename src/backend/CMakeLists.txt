add_library(parkere_backend_ports INTERFACE)
target_include_directories(parkere_backend_ports INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(parkere_backend_ports INTERFACE cxx_std_20)
target_link_libraries(parkere_backend_ports INTERFACE
    parkere_common
    parkere_domain
    parkere_math_timebase
)

add_library(parkere_backend_history STATIC
    history/in_memory_estimate_history.cpp
)
target_link_libraries(parkere_backend_history
    PRIVATE parkere_build_options
    PUBLIC parkere_backend_ports
)

add_library(parkere_backend_app STATIC
    app/estimate_projector.cpp
    app/step_input_assembler.cpp
    app/weights_provider.cpp
    app/occupancy_estimation_service.cpp
)
target_link_libraries(parkere_backend_app
    PRIVATE parkere_build_options
    PUBLIC
        parkere_backend_history
        parkere_backend_ports
        parkere_math_engine
)

add_library(parkere_backend_adapters STATIC
    adapters/helsinki_area_names_data.cpp
    adapters/helsinki/helsinki_polygon_source.cpp
    adapters/helsinki/helsinki_traffic_source.cpp
    adapters/fintraffic_facility_source.cpp
    adapters/holiday_day_context_provider.cpp
    adapters/tampere/tampere_polygon_source.cpp
    adapters/tampere/digitraffic_sensor_catalog.cpp
    adapters/tampere/digitraffic_flow_source.cpp
)
# generated name data uses a source-root include
target_include_directories(parkere_backend_adapters PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_backend_adapters
    PRIVATE
        parkere_build_options
        parkere_vendor_headers
    PUBLIC parkere_backend_ports
)

add_library(parkere_backend_api STATIC
    api/parkere_api.cpp
    api/city_parkere_api.cpp
)
target_link_libraries(parkere_backend_api
    PRIVATE parkere_build_options
    PUBLIC
        parkere_backend_app
        parkere_backend_history
        parkere_backend_ports
        parkere_contract
)

add_library(parkere_backend INTERFACE)
target_link_libraries(parkere_backend INTERFACE
    parkere_backend_api
    parkere_backend_adapters
)
