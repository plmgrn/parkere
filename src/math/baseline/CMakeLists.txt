add_library(parkere_math_baseline STATIC
    baseline_table.cpp
    profile_baseline_model.cpp
)
target_compile_features(parkere_math_baseline PUBLIC cxx_std_20)
target_include_directories(parkere_math_baseline PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_math_baseline
    PRIVATE parkere_build_options
    PUBLIC
        parkere_common
        parkere_domain
        parkere_math_stats
        parkere_math_timebase
)
