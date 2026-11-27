add_library(parkere_math_attribution STATIC
    sensor_polygon_weights.cpp
    directional_kernel_mapper.cpp
)
target_compile_features(parkere_math_attribution PUBLIC cxx_std_20)
target_include_directories(parkere_math_attribution PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_math_attribution
    PRIVATE parkere_build_options
    PUBLIC
        parkere_common
        parkere_domain
        parkere_math_geo
        parkere_math_traffic
)
