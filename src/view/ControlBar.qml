import QtQuick
import QtQuick.Controls

Rectangle {
    id: controlBar

    property string selectedDate: ""
    property string selectedTime: ""
    signal dateChanged(string value)
    signal timeChanged(string value)

    radius: 5
    color: "#ffffff"
    border.color: "#dce5df"

    Row {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Button {
            width: 91
            height: parent.height
            text: "Date"
            font.pixelSize: 8
        }

        Button {
            width: 84
            height: parent.height
            text: "Time"
            font.pixelSize: 8
        }

        Button {
            width: 112
            height: parent.height
            text: "Traffic layer"
            font.pixelSize: 8
        }
    }
}
