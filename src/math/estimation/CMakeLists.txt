add_library(parkere_math_estimation STATIC accumulating_estimator.cpp)
target_compile_features(parkere_math_estimation PUBLIC cxx_std_20)
target_include_directories(parkere_math_estimation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_math_estimation
    PRIVATE parkere_build_options
    PUBLIC parkere_math_stats parkere_math_timebase
)
