
add_subdirectory(domain)

option(PARKERE_BUILD_MATH "Build the optional parkere_math component" ON)

if(PARKERE_BUILD_MATH)
    add_subdirectory(math)
endif()
cmake_minimum_required(VERSION 3.21)

project(parkere VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Location Positioning)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(parkere
    main.cpp
    model/ParkingTypes.h
    model/IParkereAPI.h
    model/MockParkereAPI.h
    model/MockParkereAPI.cpp
    model/ParkingAreaListModel.h
    model/ParkingAreaListModel.cpp
    model/SelectionModel.h
    model/SelectionModel.cpp
    model/StatusModel.h
    model/StatusModel.cpp
    controller/MapController.h
    controller/MapController.cpp
)

# Includes are written relative to src/, e.g. "model/ParkingTypes.h"
target_include_directories(parkere PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

qt_add_qml_module(parkere
    URI Parkere
    VERSION 1.0
    QML_FILES
        view/Main.qml
        view/ParkingMap.qml
        view/ParkingAreaList.qml
        view/FilterPanel.qml
        view/ControlBar.qml
        view/AreaDetailsPanel.qml
)

# Do not open a console window next to the application on Windows
set_target_properties(parkere PROPERTIES
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(parkere PRIVATE
    Qt6::Quick
    Qt6::Location
    Qt6::Positioning
)
