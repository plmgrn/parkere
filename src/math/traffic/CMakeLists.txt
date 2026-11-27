add_library(parkere_math_traffic STATIC rate_to_count_normalizer.cpp)
target_compile_features(parkere_math_traffic PUBLIC cxx_std_20)
target_include_directories(parkere_math_traffic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_math_traffic
    PRIVATE parkere_build_options
    PUBLIC
        parkere_common
        parkere_domain
        parkere_math_stats
        parkere_math_timebase
)
