add_library(parkere_math INTERFACE)

target_compile_features(parkere_math INTERFACE cxx_std_20)
target_include_directories(parkere_math INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(parkere_math INTERFACE parkere_domain parkere_common)

add_subdirectory(geo)
add_subdirectory(stats)
add_subdirectory(timebase)
add_subdirectory(traffic)
add_subdirectory(attribution)
add_subdirectory(baseline)
add_subdirectory(estimation)
add_subdirectory(engine)

target_link_libraries(parkere_math INTERFACE
    parkere_math_geo
    parkere_math_stats
    parkere_math_timebase
    parkere_math_traffic
    parkere_math_attribution
    parkere_math_baseline
    parkere_math_estimation
    parkere_math_engine
)
