
find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    Location
    Positioning
)
qt_standard_project_setup()

#TODO subdirectory / component handling more cleanly
add_subdirectory(domain)

add_subdirectory(api)

if(PARKERE_BUILD_MATH)
    add_subdirectory(math)
endif()

#Needs to be last in compiling to link correctly
add_subdirectory(backend)

qt_add_executable(parkere
    main.cpp
    model/ParkingTypes.h
    model/IParkereAPI.h
    model/MockParkereAPI.h
    model/MockParkereAPI.cpp
    model/ParkingAreaListModel.h
    model/ParkingAreaListModel.cpp
    model/TrafficStationListModel.h
    model/TrafficStationListModel.cpp
    model/MapLayersModel.h
    model/MapLayersModel.cpp
    model/SelectionModel.h
    model/SelectionModel.cpp
    model/StatusModel.h
    model/StatusModel.cpp
    controller/MapController.h
    controller/MapController.cpp
)

target_compile_features(parkere PRIVATE cxx_std_20)

target_include_directories(parkere PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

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
        view/StatusBanner.qml
)

set_target_properties(parkere PROPERTIES
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(parkere PRIVATE
    parkere_api
    parkere_backend
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Location
    Qt6::Positioning
)
