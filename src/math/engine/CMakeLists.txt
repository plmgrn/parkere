add_library(parkere_math_engine STATIC
    estimation_engine.cpp
    last_good_flow_store.cpp
)
target_compile_features(parkere_math_engine PUBLIC cxx_std_20)
target_include_directories(parkere_math_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_math_engine
    PRIVATE parkere_build_options
    PUBLIC
        parkere_common
        parkere_domain
        parkere_math_attribution
        parkere_math_baseline
        parkere_math_estimation
        parkere_math_traffic
        parkere_math_timebase
)
