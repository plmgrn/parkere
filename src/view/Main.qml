import QtQuick
import QtQuick.Controls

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
    required property var selectionModel
    required property var statusModel

    property string selectedAreaId: ""
    property string selectedDate: ""
    property string selectedTime: ""
    property var parkingAreas: []

    ParkingMap {
        id: parkingMap

        anchors.fill: parent
        areaModel: window.areaModel
        selectedAreaId: window.selectionModel.selectedAreaId
        onAreaClicked: window.mapController.selectArea(areaId)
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

        Label {
            anchors.left: parent.left
            anchors.leftMargin: 190
            anchors.verticalCenter: parent.verticalCenter
            text: "⌖  Find parking"
            color: "#126f76"
            font.pixelSize: 11
        }

        Label {
            anchors.left: parent.left
            anchors.leftMargin: 275
            anchors.verticalCenter: parent.verticalCenter
            text: "♡  Saved places"
            color: "#71807d"
            font.pixelSize: 11
        }

        Label {
            anchors.right: parent.right
            anchors.rightMargin: 54
            anchors.verticalCenter: parent.verticalCenter
            text: "Data updated 2 min ago"
            color: "#98a5a1"
            font.pixelSize: 9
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
                text: "TAMPERE CITY CENTRE"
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
                width: parent.width
                height: 70
            }

            ParkingAreaList {
                width: parent.width
                anchors.topMargin: 2
                height: parent.height - 155
                model: window.areaModel
                selectedAreaId: window.selectionModel.selectedAreaId
                onAreaSelected: function(areaId) {
                    window.mapController.selectArea(areaId)
                }
            }
        }
    }

    ControlBar {
        id: controlBar

        anchors.top: topBar.bottom
        anchors.left: sidebar.right
        anchors.leftMargin: 12
        width: 310
        height: 48
        selectedDate: window.selectedDate
        selectedTime: window.selectedTime
        onDateChanged: window.selectedDate = selectedDate
        onTimeChanged: window.selectedTime = selectedTime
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
        height: 500
        visible: window.selectionModel.hasSelection
        area: window.selectionModel.selectedArea
        selectedTime: window.selectionModel.selectedTime
        onCloseRequested: window.mapController.clearSelection()
    }

}
