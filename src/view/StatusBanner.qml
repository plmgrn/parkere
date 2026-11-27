import QtQuick
import QtQuick.Controls

Rectangle {
    id: statusBanner

    required property var statusModel
    required property var controller
    property bool successVisible: true

    implicitHeight: 34
    radius: 5
    color: statusBanner.statusModel.loading
           ? "#edf5f4"
           : statusBanner.statusModel.hasError
             ? "#fff0ee"
             : "#edf6f1"
    border.color: statusBanner.statusModel.loading
                  ? "#b8d5d1"
                  : statusBanner.statusModel.hasError
                    ? "#edbbb5"
                    : "#bed8c9"

    visible: statusBanner.statusModel.loading
             || statusBanner.statusModel.hasError
             || (statusBanner.statusModel.message !== ""
                 && statusBanner.successVisible)

    Connections {
        target: statusBanner.statusModel
        /**
         * @brief Shows a new status message while status is active.
         * @return Nothing.
         */
        function onStatusChanged() {
            if (statusBanner.statusModel.loading
                    || statusBanner.statusModel.hasError
                    || statusBanner.statusModel.message !== "")
                statusBanner.successVisible = true
        }
    }

    // @owner This presentation-only delay is owned by StatusBanner.
    Timer {
        id: successTimer

        interval: 5000
        repeat: false
        running: !statusBanner.statusModel.loading
                 && !statusBanner.statusModel.hasError
                 && statusBanner.statusModel.message !== ""
        onTriggered: statusBanner.successVisible = false
    }

    Row {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 8
        spacing: 8

        BusyIndicator {
            anchors.verticalCenter: parent.verticalCenter
            width: 18
            height: 18
            running: statusBanner.statusModel.loading
            visible: statusBanner.statusModel.loading
        }

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 7
            height: 7
            radius: 4
            visible: !statusBanner.statusModel.loading
            color: statusBanner.statusModel.hasError ? "#c44d43" : "#3f8f87"
        }

        Label {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 150
            text: statusBanner.statusModel.loading
                  ? "Updating parking data..."
                  : statusBanner.statusModel.message
            color: statusBanner.statusModel.hasError ? "#9f3e36" : "#55736e"
            font.pixelSize: 9
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        Label {
            anchors.verticalCenter: parent.verticalCenter
            width: 82
            visible: !statusBanner.statusModel.loading
                     && !statusBanner.statusModel.hasError
                     && statusBanner.statusModel.lastUpdated
            text: statusBanner.statusModel.lastUpdated
                  ? Qt.formatTime(statusBanner.statusModel.lastUpdated, "HH:mm")
                  : ""
            color: "#81908c"
            font.pixelSize: 8
            horizontalAlignment: Text.AlignRight
        }

        Button {
            anchors.verticalCenter: parent.verticalCenter
            width: 58
            height: 24
            visible: statusBanner.statusModel.hasError
            text: "Retry"
            font.pixelSize: 8
            onClicked: statusBanner.controller.refresh()
        }
    }
}
