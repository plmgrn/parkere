import QtQuick
import QtQuick.Controls

Rectangle {
    id: controlBar

    required property var controller
    property var selectedTime

    function selectedHour() {
        return selectedTime && selectedTime.getHours !== undefined
                ? selectedTime.getHours() : 0
    }

    radius: 5
    color: "#ffffff"
    border.color: "#dce5df"

    Row {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Button {
            width: 100
            height: parent.height
            text: selectedTime && selectedTime.getFullYear !== undefined
                  ? Qt.formatDate(selectedTime, "dd.MM.yyyy") : "Date"
            font.pixelSize: 8
            onClicked: {
                const now = new Date()
                now.setHours(controlBar.selectedHour(), 0, 0, 0)
                controlBar.controller.setSelectedTime(now)
            }
        }

        ComboBox {
            width: 90
            height: parent.height
            font.pixelSize: 8
            model: ["00:00", "01:00", "02:00", "03:00", "04:00", "05:00",
                "06:00", "07:00", "08:00", "09:00", "10:00", "11:00",
                "12:00", "13:00", "14:00", "15:00", "16:00", "17:00",
                "18:00", "19:00", "20:00", "21:00", "22:00", "23:00"]
            currentIndex: controlBar.selectedHour()
            onActivated: {
                const time = new Date(controlBar.selectedTime)
                time.setHours(currentIndex, 0, 0, 0)
                controlBar.controller.setSelectedTime(time)
            }
        }

        Button {
            width: 112
            height: parent.height
            text: "Refresh"
            font.pixelSize: 8
            onClicked: controlBar.controller.refresh()
        }
    }
}
