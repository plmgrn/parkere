import QtQuick
import QtQuick.Controls

Column {
    id: filterPanel

    required property var areaModel
    spacing: 7

    TextField {
        id: searchField

        width: parent.width
        height: 29
        placeholderText: "⌕  Search by name or address"
        font.pixelSize: 10
        leftPadding: 10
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
            text: "Zone"
            color: "#687b77"
            font.pixelSize: 8
            width: (parent.width - 6) / 2
        }
        Label {
            text: "Type"
            color: "#687b77"
            font.pixelSize: 8
            width: (parent.width - 6) / 2
        }
    }

    Row {
        width: parent.width
        spacing: 6

        ComboBox {
            id: zoneCombo
            width: (parent.width - 6) / 2
            height: 27
            model: filterPanel.areaModel.zoneOptions
            font.pixelSize: 9
            onActivated: filterPanel.areaModel.setZoneFilter(currentText)
        }
        ComboBox {
            id: typeCombo
            width: (parent.width - 6) / 2
            height: 27
            model: ["All parking", "Paid", "Parking disc", "Free"]
            font.pixelSize: 9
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
}
