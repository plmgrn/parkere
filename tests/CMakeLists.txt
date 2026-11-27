include(FetchContent)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Positioning)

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
target_link_libraries(parkere_math_tests PRIVATE parkere_build_options)
target_link_libraries(parkere_math_tests PRIVATE parkere_math GTest::gtest_main)

add_executable(parkere_backend_tests
    backend/parkere_api_test.cpp
    backend/helsinki_polygon_source_test.cpp
    backend/helsinki_traffic_source_test.cpp)
target_compile_features(parkere_backend_tests PRIVATE cxx_std_20)
target_include_directories(parkere_backend_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(parkere_backend_tests PRIVATE
    parkere_build_options
    parkere_backend
    GTest::gtest_main
)

add_executable(parkere_fintraffic_tests backend/fintraffic_facility_source_test.cpp)
target_compile_features(parkere_fintraffic_tests PRIVATE cxx_std_20)
target_include_directories(parkere_fintraffic_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(parkere_fintraffic_tests PRIVATE
    parkere_build_options
    parkere_backend
    GTest::gtest_main
)

add_executable(parkere_ui_tests
    ui/payment_schedule_test.cpp
    ui/parking_facility_model_test.cpp
    ${PROJECT_SOURCE_DIR}/src/model/ParkingFacilityListModel.cpp
    ${PROJECT_SOURCE_DIR}/src/model/ParkingAreaListModel.cpp
    ${PROJECT_SOURCE_DIR}/src/model/SelectionModel.cpp)
target_compile_features(parkere_ui_tests PRIVATE cxx_std_20)
target_include_directories(parkere_ui_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(parkere_ui_tests PRIVATE
    parkere_build_options
    parkere_contract
    parkere_domain
    Qt6::Core
    Qt6::Positioning
    GTest::gtest_main)
set_target_properties(parkere_ui_tests PROPERTIES AUTOMOC ON)

include(GoogleTest)
gtest_discover_tests(parkere_math_tests)
gtest_discover_tests(parkere_backend_tests)
gtest_discover_tests(parkere_fintraffic_tests)
gtest_discover_tests(parkere_ui_tests)
