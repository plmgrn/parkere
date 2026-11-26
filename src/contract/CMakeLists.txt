add_library(parkere_contract INTERFACE)

target_include_directories(parkere_contract INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(parkere_contract INTERFACE cxx_std_20)
target_link_libraries(parkere_contract INTERFACE parkere_domain)
