add_library(parkere_domain INTERFACE)

target_include_directories(parkere_domain INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(parkere_domain INTERFACE cxx_std_17)
