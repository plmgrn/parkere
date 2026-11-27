
cmake_minimum_required(VERSION 3.21)

project(parkere VERSION 0.1 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(parkere_build_options INTERFACE)
if(MSVC)
    target_compile_options(parkere_build_options INTERFACE /W4 /WX)
else()
    target_compile_options(parkere_build_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
endif()

# imported targets carry include dirs and link flags on every OS
#find_package(OpenSSL REQUIRED)
#find_package(cpr CONFIG REQUIRED)

option(PARKERE_BUILD_TESTS
    "Build Parkere test executables"
    OFF
)

add_subdirectory(src)
if(PARKERE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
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


# ------------------------------------------
# Platform-specific deployment target
# ------------------------------------------

if(WIN32)
    # windeployqt is exposed as an imported target by Qt6Core's config package
    find_package(Qt6 REQUIRED COMPONENTS Core)

    set(PARKERE_DEPLOY_DIR "${CMAKE_BINARY_DIR}/deploy")

    add_custom_target(parkere_deploy
        # Start from a clean folder so removed dependencies do not linger
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${PARKERE_DEPLOY_DIR}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PARKERE_DEPLOY_DIR}"

        # Copy the executable itself
        COMMAND ${CMAKE_COMMAND} -E copy
                "$<TARGET_FILE:parkere>"
                "${PARKERE_DEPLOY_DIR}"

        # Scan only our QML sources for imports
        # (Quick, Location, Positioning).
        # The repo root would also pull in third_party and build output.
        COMMAND "$<TARGET_FILE:Qt6::windeployqt>"
                "$<IF:$<CONFIG:Debug>,--debug,--release>"
                --no-translations
                --qmldir "${CMAKE_SOURCE_DIR}/src/view"
                "${PARKERE_DEPLOY_DIR}/parkere.exe"

        DEPENDS parkere
        COMMENT "Deploying parkere runtime dependencies to ${PARKERE_DEPLOY_DIR}"
        VERBATIM
    )
endif()
