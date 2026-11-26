import QtQuick
import QtQuick.Controls

Column {
    id: filterPanel

    required property var areaModel
    required property var controller
    spacing: 7

    TextField {
        id: searchField

        width: parent.width
        height: 29
        placeholderText: "⌕  Search areas by name or address"
        font.pixelSize: 10
        color: "black"
        leftPadding: 10
        enabled: filterPanel.controller.sourceMode !== "facilities"
        onTextChanged: filterPanel.areaModel.setSearchText(text)
        background: Rectangle {
            radius: 4
            color: "white"
            border.color: "#d5dfdc"
        }
    }

    Row {
        width: parent.width
        spacing: 6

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

        ComboBox {
            id: sourceCombo
            width: (parent.width - 6) / 2
            height: 27
            model: ["All", "API parking polygons", "Fintraffic facilities"]
            currentIndex: filterPanel.controller.sourceMode === "areas" ? 1
                          : filterPanel.controller.sourceMode === "facilities" ? 2 : 0
            font.pixelSize: 9
            onActivated: function(index) {
                filterPanel.controller.setSourceMode(
                    index === 1 ? "areas" : index === 2 ? "facilities" : "all")
            }
        }
        ComboBox {
            id: typeCombo
            width: (parent.width - 6) / 2
            height: 27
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
