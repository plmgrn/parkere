add_library(parkere_common INTERFACE)

target_include_directories(parkere_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(parkere_common INTERFACE cxx_std_20)
