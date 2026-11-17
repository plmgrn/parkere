
cmake_minimum_required(VERSION 3.21)

project(parkere VERSION 0.1 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(PARKERE_BUILD_MATH
    "Build the optional parkere_math component"
    ON
)

option(PARKERE_BUILD_TESTS
    "Build Parkere test executables"
    OFF
)

add_subdirectory(src)
if(PARKERE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(PARKERE_BUILD_MATH)
    target_link_libraries(parkere PRIVATE parkere_math)
    target_compile_definitions(parkere PRIVATE PARKERE_HAS_MATH=1)
endif()

find_program(CLANG_UML_EXECUTABLE NAMES clang-uml)

if(CLANG_UML_EXECUTABLE)
    configure_file(
        "${PROJECT_SOURCE_DIR}/cmake/clang-uml.yml.in"
        "${PROJECT_BINARY_DIR}/.clang-uml"
        @ONLY
    )

    add_custom_target(math_uml
        COMMAND "${CLANG_UML_EXECUTABLE}" --progress
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        COMMENT "Generating math UML diagrams"
        VERBATIM
    )
else()
    message(STATUS "clang-uml not found; UML targets unavailable")
endif()

find_program(DOXYGEN_EXECUTABLE NAMES doxygen)
find_program(GRAPHVIZ_DOT_EXECUTABLE NAMES dot)

if(DOXYGEN_EXECUTABLE AND GRAPHVIZ_DOT_EXECUTABLE)
    configure_file(
        "${PROJECT_SOURCE_DIR}/cmake/Doxyfile.in"
        "${PROJECT_BINARY_DIR}/Doxyfile"
        @ONLY
    )

    add_custom_target(math_api_docs
        COMMAND "${DOXYGEN_EXECUTABLE}" "${PROJECT_BINARY_DIR}/Doxyfile"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Generating math API documentation"
        VERBATIM
    )
endif()
