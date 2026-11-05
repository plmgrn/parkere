cmake_minimum_required(VERSION 3.16)
project(parkere LANGUAGES CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(app src/main.cpp)
target_compile_features(app PRIVATE cxx_std_20)
enable_testing()
add_subdirectory(src)
add_subdirectory(tests)

if(PARKERE_BUILD_MATH)
    target_link_libraries(app PRIVATE parkere_math)
    target_compile_definitions(app PRIVATE PARKERE_HAS_MATH=1)
endif()

find_program(CLANG_UML_EXECUTABLE NAMES clang-uml)
if(CLANG_UML_EXECUTABLE)
    configure_file(
        "${PROJECT_SOURCE_DIR}/cmake/clang-uml.yml.in"
        "${PROJECT_BINARY_DIR}/.clang-uml"
        @ONLY)

    add_custom_target(math_uml
        COMMAND "${CLANG_UML_EXECUTABLE}" --progress
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        COMMENT "Generating math class and sequence diagrams"
        VERBATIM)

    add_custom_target(math_uml_mermaid
        COMMAND "${CLANG_UML_EXECUTABLE}" --progress --generator mermaid
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        COMMENT "Generating detailed math class and sequence diagrams as Mermaid"
        VERBATIM)

    add_custom_target(math_uml_verbose
        DEPENDS math_uml_mermaid
        COMMENT "Generating detailed math UML diagrams"
        VERBATIM)

    find_program(PLANTUML_EXECUTABLE NAMES plantuml)
    if(PLANTUML_EXECUTABLE)
        add_custom_target(render_math_uml
            COMMAND "${PLANTUML_EXECUTABLE}" -tsvg
                "${PROJECT_BINARY_DIR}/diagrams/math_classes.puml"
                "${PROJECT_BINARY_DIR}/diagrams/math_step_sequence.puml"
            DEPENDS math_uml
            COMMENT "Rendering math UML diagrams as SVG"
            VERBATIM)
    endif()
else()
    message(STATUS "clang-uml not found; the math_uml target is unavailable")
endif()

find_program(DOXYGEN_EXECUTABLE NAMES doxygen)
find_program(GRAPHVIZ_DOT_EXECUTABLE NAMES dot)
if(DOXYGEN_EXECUTABLE AND GRAPHVIZ_DOT_EXECUTABLE)
    configure_file(
        "${PROJECT_SOURCE_DIR}/cmake/Doxyfile.in"
        "${PROJECT_BINARY_DIR}/Doxyfile"
        @ONLY)

    add_custom_target(math_api_docs
        COMMAND "${DOXYGEN_EXECUTABLE}" "${PROJECT_BINARY_DIR}/Doxyfile"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Generating math API documentation and call graphs"
        VERBATIM)
else()
    message(STATUS "Doxygen and Graphviz are required for the math_api_docs target")
endif()
