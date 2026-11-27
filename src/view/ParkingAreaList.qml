import QtQuick
import QtQuick.Controls

Item {
    id: areaList

    property var model
    property string selectedAreaId: ""
    signal areaSelected(string areaId, var coordinate)

    /**
     * @brief Converts a payment-type value to its display label.
     * @param paymentType The payment-type value.
     * @return The corresponding label, or "Unknown".
     */
    function paymentTypeName(paymentType) {
        if (paymentType === 1)
            return "Parking disc"
        if (paymentType === 2)
            return "Free"
        return paymentType === 0 ? "Paid" : "Unknown"
    }

    Column {
        anchors.fill: parent
        spacing: 6

        Row {
            width: parent.width
            height: 22

            Label {
                width: parent.width - areaCountLabel.width
                text: "Parking areas"
                color: "#173d40"
                font.bold: true
                font.pixelSize: 10
            }
            Label {
                id: areaCountLabel
                text: areaList.model ? areaList.model.count + " areas" : "0 areas"
                color: "#9aa7a3"
                font.pixelSize: 8
            }
        }

        Label {
            visible: listView.count === 0
            width: parent.width
            height: 36
            text: "Parking areas will appear here"
            color: "#9aa7a3"
            font.pixelSize: 10
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        ListView {
            id: listView

            width: parent.width
            height: parent.height - 28
            clip: true
            model: areaList.model
            delegate: Rectangle {
                width: listView.width
                height: 52
                color: model.areaId === areaList.selectedAreaId ? "#f1f7f3" : "white"
                border.color: "#e7eeea"
                border.width: 1

                Rectangle {
                    width: 3
                    height: parent.height - 12
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    color: listView.areaColor(model.level)
                }

                Column {
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        text: model.name
                        color: "#173d40"
                        font.bold: true
                        font.pixelSize: 10
                    }
                    Label {
                        text: model.zone + "  ·  " + areaList.paymentTypeName(model.paymentType)
                        color: "#879691"
                        font.pixelSize: 8
                    }
                }

                Column {
                    anchors.right: parent.right
                    anchors.rightMargin: 9
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        anchors.right: parent.right
                        text: listView.availabilityName(model.level)
                        color: listView.areaColor(model.level)
                        font.bold: true
                        font.pixelSize: 7
                    }
                    Label {
                        anchors.right: parent.right
                        text: model.capacity < 0 ? "-- spaces" : model.capacity + " spaces"
                        color: "#314d4d"
                        font.bold: true
                        font.pixelSize: 10
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: areaList.areaSelected(model.areaId, model.center)
                }
            }

            /**
             * @brief Gets the display color for an occupancy level.
             * @param level The occupancy-level value.
             * @return The corresponding color.
             * @policy Display levels come from ScoreLevelPolicy through the API.
             */
            function areaColor(level) {
                if (level === 1)
                    return "#3f8f87"
                if (level === 2)
                    return "#e2a33a"
                if (level === 3)
                    return "#d85a4e"
                return "#9aaba7"
            }

            /**
             * @brief Gets the display label for an occupancy level.
             * @param level The occupancy-level value.
             * @return The corresponding label, or "NO ESTIMATE".
             * @policy Display levels come from ScoreLevelPolicy through the API.
             */
            function availabilityName(level) {
                if (level === 1)
                    return "LIKELY FREE"
                if (level === 2)
                    return "FILLING UP"
                if (level === 3)
                    return "LIKELY FULL"
                return "NO ESTIMATE"
            }
        }
    }
}
