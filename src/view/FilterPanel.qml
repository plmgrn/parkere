import QtQuick
import QtQuick.Controls

Column {
    id: filterPanel

    spacing: 7

    TextField {
        id: searchField

        width: parent.width
        height: 29
        placeholderText: "⌕  Search by name or address"
        font.pixelSize: 10
        leftPadding: 10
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
            width: (parent.width - 6) / 2
            height: 27
            model: ["All zones"]
            font.pixelSize: 9
        }
        ComboBox {
            width: (parent.width - 6) / 2
            height: 27
            model: ["All parking"]
            font.pixelSize: 9
        }
    }
}
