include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googletest)

add_executable(parkere_math_tests
    stats/gaussian_test.cpp
    geo/geodesy_test.cpp
    traffic/rate_to_count_normalizer_test.cpp
    attribution/directional_kernel_mapper_test.cpp
    estimation/accumulating_estimator_test.cpp
    baseline/profile_baseline_model_test.cpp
    engine/estimation_engine_test.cpp)
target_compile_features(parkere_math_tests PRIVATE cxx_std_20)
target_include_directories(parkere_math_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(parkere_math_tests PRIVATE parkere_math GTest::gtest_main)

add_executable(parkere_backend_tests
    backend/parkere_api_test.cpp)
target_compile_features(parkere_backend_tests PRIVATE cxx_std_20)
target_include_directories(parkere_backend_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(parkere_backend_tests PRIVATE parkere_backend GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(parkere_math_tests)
gtest_discover_tests(parkere_backend_tests)
