import QtQuick
import QtQuick.Controls

Column {
    id: filterPanel

    required property var areaModel
    required property var facilityModel
    required property var controller
    spacing: 4

    TextField {
        id: searchField

        width: parent.width
        height: 27
        placeholderText: "⌕  Search areas and facilities"
        font.pixelSize: 10
        color: "black"
        leftPadding: 10
        onTextChanged: {
            filterPanel.areaModel.setSearchText(text)
            filterPanel.facilityModel.setSearchText(text)
        }
        background: Rectangle {
            radius: 4
            color: "white"
            border.color: "#d5dfdc"
        }
    }

    Row {
        width: parent.width
        spacing: 6
        height: 10

        Label {
            text: "Data source"
            color: "#687b77"
            font.pixelSize: 8
            width: (parent.width - 6) / 2
        }
        Label {
            text: "Payment"
            color: "#687b77"
            font.pixelSize: 8
            width: (parent.width - 6) / 2
        }
    }

    Row {
        width: parent.width
        spacing: 6

        Rectangle {
            id: sourceSelector
            width: (parent.width - 6) / 2
            height: 25
            radius: 5
            color: "#e3e3e3"

            Row {
                anchors.fill: parent
                anchors.margins: 2
                spacing: 2

                Button {
                    width: (sourceSelector.width - 8) / 3
                    height: sourceSelector.height - 4
                    padding: 0
                    background: Rectangle {
                        radius: 4
                        color: filterPanel.controller.sourceMode === "all"
                               ? '#173d40' : "transparent"
                    }
                    contentItem: Label {
                        text: "All"
                        color: filterPanel.controller.sourceMode === "all"
                               ? "white" : "#465451"
                        font.pixelSize: 8
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: filterPanel.controller.setSourceMode("all")
                }

                Button {
                    width: (sourceSelector.width - 8) / 3
                    height: sourceSelector.height - 4
                    padding: 0
                    background: Rectangle {
                        radius: 4
                        color: filterPanel.controller.sourceMode === "areas"
                               ? "#173d40" : "transparent"
                    }
                    contentItem: Label {
                        text: "Areas"
                        color: filterPanel.controller.sourceMode === "areas"
                               ? "white" : "#465451"
                        font.pixelSize: 8
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: filterPanel.controller.setSourceMode("areas")
                }

                Button {
                    width: (sourceSelector.width - 8) / 3
                    height: sourceSelector.height - 4
                    padding: 0
                    background: Rectangle {
                        radius: 4
                        color: filterPanel.controller.sourceMode === "facilities"
                               ? "#173d40" : "transparent"
                    }
                    contentItem: Label {
                        text: "Fintraffic"
                        color: filterPanel.controller.sourceMode === "facilities"
                               ? "white" : "#465451"
                        font.pixelSize: 8
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    onClicked: filterPanel.controller.setSourceMode("facilities")
                }
            }
        }

        ComboBox {
            id: typeCombo
            width: (parent.width - 6) / 2
            height: 25
            model: ["All parking", "Paid", "Parking disc", "Free"]
            font.pixelSize: 9
            enabled: filterPanel.controller.sourceMode !== "facilities"
                     && filterPanel.controller.currentCity !== "Helsinki"
            onActivated: {
                if (currentText === "Paid")
                    filterPanel.areaModel.setPaymentTypeFilter(0)
                else if (currentText === "Parking disc")
                    filterPanel.areaModel.setPaymentTypeFilter(1)
                else if (currentText === "Free")
                    filterPanel.areaModel.setPaymentTypeFilter(2)
                else
                    filterPanel.areaModel.setPaymentTypeFilter(-1)
            }
        }
    }

    Connections {
        target: filterPanel.controller
        function onCurrentCityChanged() {
            if (filterPanel.controller.currentCity === "Helsinki") {
                typeCombo.currentIndex = 0
                filterPanel.areaModel.setPaymentTypeFilter(-1)
            }
        }
    }
}
