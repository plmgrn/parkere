import QtQuick
import QtQuick.Controls

Rectangle {
    id: controlBar

    required property var controller
    property var selectedTime

    function shiftDate(days) {
        if (!selectedTime || selectedTime.getDate === undefined)
            return
        const time = new Date(selectedTime)
        time.setDate(time.getDate() + days)
        controller.setSelectedTime(time)
    }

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
            width: 24
            height: parent.height
            text: "‹"
            font.pixelSize: 8
            onClicked: controlBar.shiftDate(-1)
        }

        Label {
            width: 82
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            text: selectedTime && selectedTime.getFullYear !== undefined
                  ? Qt.formatDate(selectedTime, "dd.MM.yyyy") : "Date"
            font.pixelSize: 8
        }

        Button {
            width: 24
            height: parent.height
            text: "›"
            font.pixelSize: 8
            onClicked: controlBar.shiftDate(1)
        }

        ComboBox {
            width: 80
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
            width: 100
            height: parent.height
            text: "Refresh"
            font.pixelSize: 8
            onClicked: controlBar.controller.refresh()
        }
    }
}
