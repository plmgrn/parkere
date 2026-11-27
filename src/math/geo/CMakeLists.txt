add_library(parkere_math_geo STATIC geodesy.cpp)
target_compile_features(parkere_math_geo PUBLIC cxx_std_20)
target_include_directories(parkere_math_geo PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(parkere_math_geo
    PRIVATE parkere_build_options
    PUBLIC parkere_common parkere_domain
)
