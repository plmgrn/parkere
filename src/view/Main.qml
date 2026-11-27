import QtQuick
import QtQuick.Controls
import QtPositioning

ApplicationWindow {
    id: window

    width: 1280
    height: 800
    minimumWidth: 960
    minimumHeight: 640
    visible: true
    title: "Parkere"

    // Set from main.cpp
    required property var mapController
    required property var areaModel
    required property var facilityModel
    required property var trafficStationModel
    required property var mapLayersModel
    required property var selectionModel
    required property var statusModel

    ParkingMap {
        id: parkingMap

        anchors {
            top: topBar.bottom
            left: sidebar.right
            right: parent.right
            bottom: parent.bottom
        }
        areaModel: window.areaModel
        facilityModel: window.facilityModel
        sourceMode: window.mapController.sourceMode
        trafficStationModel: window.trafficStationModel
        trafficLayerVisible: window.mapLayersModel.trafficVisible
        selectedAreaId: window.selectionModel.selectedAreaId
        mapCenter: window.mapController.currentCity === "Tampere"
                   ? QtPositioning.coordinate(61.4978, 23.7609)
                   : QtPositioning.coordinate(60.1699, 24.9384)
        onAreaClicked: function(areaId, coordinate) {
            window.mapController.selectArea(areaId)
            parkingMap.focusOnCoordinate(coordinate)
        }
        onFacilityClicked: function(facilityId, coordinate) {
            window.mapController.selectFacility(facilityId)
            parkingMap.focusOnCoordinate(coordinate)
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "#dce5df"
        border.width: 1
    }

    Rectangle {
        id: topBar

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 44
        color: "white"

        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            width: parent.width * 0.25
            height: 2
            color: "#16756f"
        }

        Label {
            anchors.left: parent.left
            anchors.leftMargin: 18
            anchors.verticalCenter: parent.verticalCenter
            text: "▣  parkere"
            color: "#145b61"
            font.bold: true
            font.pixelSize: 13
        }

        ComboBox {
            id: citySelector
            anchors.right: parent.right
            anchors.rightMargin: 18
            anchors.verticalCenter: parent.verticalCenter
            width: 150
            model: ["Helsinki", "Tampere"]
            currentIndex: window.mapController.currentCity === "Tampere" ? 1 : 0
            onActivated: window.mapController.setCity(currentText)
        }

    }

    Rectangle {
        id: sidebar

        anchors {
            top: topBar.bottom
            bottom: parent.bottom
            left: parent.left
        }
        width: 320
        color: "#ffffff"

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10

            Label {
                text: window.mapController.currentCity === "Tampere"
                      ? "TAMPERE CITY CENTRE"
                      : "HELSINKI"
                color: "#81908c"
                font.pixelSize: 8
                font.letterSpacing: 1.2
            }

            Label {
                text: "Find parking"
                color: "#173d40"
                font.pixelSize: 18
            }

            FilterPanel {
                id: filterPanel
                width: parent.width
                height: 70
                areaModel: window.areaModel
                facilityModel: window.facilityModel
                controller: window.mapController
            }

            ParkingAreaList {
                width: parent.width
                anchors.topMargin: 2
                height: window.mapController.sourceMode === "all"
                        ? (parent.height - (window.mapController.currentCity === "Helsinki" ? 189 : 161)) / 2
                        : parent.height - (window.mapController.currentCity === "Helsinki" ? 189 : 161)
                model: window.areaModel
                selectedAreaId: window.selectionModel.selectedAreaId
                visible: window.mapController.sourceMode !== "facilities"
                onAreaSelected: function(areaId, coordinate) {
                    window.mapController.selectArea(areaId)
                    parkingMap.focusOnCoordinate(coordinate)
                }
            }

            ParkingFacilityList {
                width: parent.width
                anchors.topMargin: 2
                height: window.mapController.sourceMode === "all"
                        ? (parent.height - (window.mapController.currentCity === "Helsinki" ? 189 : 161)) / 2
                        : parent.height - (window.mapController.currentCity === "Helsinki" ? 189 : 161)
                model: window.facilityModel
                selectedFacilityId: window.selectionModel.selectedAreaId
                visible: window.mapController.sourceMode !== "areas"
                onFacilitySelected: function(facilityId, coordinate) {
                    window.mapController.selectFacility(facilityId)
                    parkingMap.focusOnCoordinate(coordinate)
                }
            }
        }
    }

    ControlBar {
        id: controlBar

        anchors.top: topBar.bottom
        anchors.left: sidebar.right
        anchors.leftMargin: 12
        width: 500
        height: 48
        controller: window.mapController
        mapLayersModel: window.mapLayersModel
        selectedTime: window.selectionModel.selectedTime
    }

    StatusBanner {
        anchors.top: controlBar.bottom
        anchors.left: controlBar.left
        anchors.topMargin: 6
        width: controlBar.width
        height: 24
        statusModel: window.statusModel
        controller: window.mapController
    }

    AreaDetailsPanel {
        id: areaDetailsPanel

        anchors {
            top: topBar.bottom
            right: parent.right
            topMargin: 38
            rightMargin: 28
        }
        width: 294
        height: 460
        visible: window.selectionModel.hasSelection
                 && !window.selectionModel.selectedArea.isFacility
        area: window.selectionModel.selectedArea
        onCloseRequested: window.mapController.clearSelection()
    }

    FacilityDetailsPanel {
        anchors {
            top: topBar.bottom
            right: parent.right
            topMargin: 38
            rightMargin: 28
        }
        width: 294
        height: 300
        visible: window.selectionModel.hasSelection
                 && window.selectionModel.selectedArea.isFacility === true
        facility: window.selectionModel.selectedArea
        facilityModel: window.facilityModel
        onCloseRequested: window.mapController.clearSelection()
    }

}
