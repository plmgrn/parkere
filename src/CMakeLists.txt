
find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    Location
    Positioning
)
qt_standard_project_setup()

# Opt in to current Qt behavior so configure stops warning about unset policies
qt_policy(SET QTP0001 NEW)   # QML resources under :/qt/qml/ (check your QML-loading code first)
qt_policy(SET QTP0004 NEW)   # qmldir files for QML subdirectories

# Shared targets are configured before the components that consume them.
add_subdirectory(common)

add_subdirectory(domain)

add_subdirectory(contract)

add_subdirectory(third_party)

add_subdirectory(http)

add_subdirectory(math)

add_subdirectory(backend)

qt_add_executable(parkere
    main.cpp
    common/score_level_policy.hpp
    common/facility_occupancy_policy.hpp
    common/facility_freshness_policy.hpp
    common/time_utils.hpp
    domain/traffic/data_quality.hpp
    domain/traffic/directed_sensor.hpp
    domain/traffic/raw_flow_observation.hpp
    domain/traffic/time_bin.hpp
    contract/ParkingTypes.h
    domain/parking/parking_area_data.hpp
    domain/parking/parking_facility_data.hpp
    contract/ParkingFacility.h
    contract/IParkereAPI.h
    contract/ICitySelector.h
    model/ParkingAreaFilterModel.h
    model/ParkingAreaFilterModel.cpp
    model/ParkingAreaListModel.h
    model/ParkingAreaListModel.cpp
    model/ParkingFacilityListModel.h
    model/ParkingFacilityListModel.cpp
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
    ${CMAKE_CURRENT_SOURCE_DIR}/controller
    ${CMAKE_CURRENT_SOURCE_DIR}/model
)

target_link_libraries(parkere PRIVATE parkere_build_options)

qt_add_qml_module(parkere
    URI Parkere
    VERSION 1.0
    QML_FILES
        view/Main.qml
        view/ParkingMap.qml
        view/ParkingAreaList.qml
        view/ParkingFacilityList.qml
        view/FilterPanel.qml
        view/ControlBar.qml
        view/AreaDetailsPanel.qml
        view/FacilityDetailsPanel.qml
        view/StatusBanner.qml
)

# Dev builds keep a console so qDebug/qWarning/qCritical output and QML load
# errors are visible; configure with -DPARKERE_CONSOLE=OFF for a release build
option(PARKERE_CONSOLE "Attach a console window to parkere.exe" ON)

if(PARKERE_CONSOLE)
    set_target_properties(parkere PROPERTIES WIN32_EXECUTABLE FALSE) # console subsystem
else()
    set_target_properties(parkere PROPERTIES WIN32_EXECUTABLE TRUE)  # GUI subsystem, no console
endif()

target_link_libraries(parkere PRIVATE
    parkere_http
    parkere_backend
    parkere_math_engine
    parkere_contract
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Location
    Qt6::Positioning
)

# MinGW only: bake libgcc, libstdc++ and libwinpthread into the exe so it does
# not need their DLLs next to it; Qt's own DLLs are still required
if(MINGW)
    target_link_options(parkere PRIVATE
        -static-libgcc            # libgcc_s_seh-1.dll
        -static-libstdc++         # libstdc++-6.dll
        -Wl,-Bstatic,--whole-archive -lwinpthread -Wl,--no-whole-archive,-Bdynamic # libwinpthread-1.dll
    )
endif()