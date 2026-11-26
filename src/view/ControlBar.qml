import QtQuick
import QtQuick.Controls

Rectangle {
    id: controlBar

    required property var controller
    required property var mapLayersModel
    property var selectedTime

    /**
     * @brief Shifts the selected date by a number of days.
     * @param days The signed number of calendar days to shift.
     * @return Nothing.
     */
    function shiftDate(days) {
        if (!selectedTime || selectedTime.getDate === undefined)
            return
        const time = new Date(selectedTime)
        time.setDate(time.getDate() + days)
        controller.setSelectedTime(time)
    }

    /**
     * @brief Gets the selected hour, defaulting to midnight when unavailable.
     * @return The selected hour from 0 through 23.
     */
    function selectedHour() {
        return selectedTime && selectedTime.getHours !== undefined
                ? selectedTime.getHours() : 0
    }

    /**
     * @brief Gets the number of days in a month.
     * @param year The calendar year.
     * @param month The 1-based calendar month.
     * @return The number of days in that month.
     */
    function dateDayCount(year, month) {
        return new Date(year, month, 0).getDate()
    }

    Popup {
        id: datePopup

        width: 290
        height: 126
        modal: true
        padding: 12
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        property int selectedYear: 0
        property int selectedMonth: 0
        property int selectedDay: 0

        onOpened: {
            const date = controlBar.selectedTime
                         ? new Date(controlBar.selectedTime)
                         : new Date()
            selectedYear = date.getFullYear()
            selectedMonth = date.getMonth() + 1
            selectedDay = date.getDate()
            yearSpinBox.value = selectedYear
            monthSpinBox.value = selectedMonth
            daySpinBox.value = selectedDay
        }

        Column {
            width: parent.width
            spacing: 8

            Label {
                text: "Select date"
                color: "#173d40"
                font.bold: true
                font.pixelSize: 10
            }

            Row {
                width: parent.width
                spacing: 6

                SpinBox {
                    id: daySpinBox
                    width: 72
                    height: 34
                    from: 1
                    to: controlBar.dateDayCount(yearSpinBox.value, monthSpinBox.value)
                    editable: true
                    textFromValue: function(value) {
                        return String(value).padStart(2, "0")
                    }
                }

                SpinBox {
                    id: monthSpinBox
                    width: 72
                    height: 34
                    from: 1
                    to: 12
                    editable: true
                    textFromValue: function(value) {
                        return String(value).padStart(2, "0")
                    }
                    onValueChanged: {
                        daySpinBox.to = controlBar.dateDayCount(
                                    yearSpinBox.value, monthSpinBox.value)
                        if (daySpinBox.value > daySpinBox.to)
                            daySpinBox.value = daySpinBox.to
                    }
                }

                SpinBox {
                    id: yearSpinBox
                    width: 82
                    height: 34
                    from: new Date().getFullYear() - 1
                    to: new Date().getFullYear() + 1
                    editable: true
                    onValueChanged: {
                        daySpinBox.to = controlBar.dateDayCount(
                                    yearSpinBox.value, monthSpinBox.value)
                        if (daySpinBox.value > daySpinBox.to)
                            daySpinBox.value = daySpinBox.to
                    }
                }
            }

            Row {
                width: parent.width
                spacing: 6

                Item {
                    width: parent.width - 150
                    height: 32
                }

                Button {
                    width: 68
                    height: 32
                    text: "Cancel"
                    onClicked: datePopup.close()
                }

                Button {
                    width: 68
                    height: 32
                    text: "Apply"
                    onClicked: {
                        const date = new Date(
                            yearSpinBox.value,
                            monthSpinBox.value - 1,
                            daySpinBox.value,
                            controlBar.selectedHour(),
                            0,
                            0,
                            0)
                        controlBar.controller.setSelectedTime(date)
                        datePopup.close()
                    }
                }
            }
        }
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

            TapHandler {
                onTapped: datePopup.open()
            }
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

        Rectangle {
            width: 138
            height: parent.height
            radius: 4
            color: "#f7faf8"
            border.color: "#dce5df"

            Row {
                anchors.fill: parent
                anchors.leftMargin: 7
                anchors.rightMargin: 6
                spacing: 5

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Map layer"
                    color: "#687b77"
                    font.pixelSize: 8
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 1

                    Label {
                        text: "Traffic volumes"
                        color: "#173d40"
                        font.bold: true
                        font.pixelSize: 8
                    }

                    Switch {
                        width: 34
                        height: 18
                        checked: controlBar.mapLayersModel.trafficVisible
                        onToggled: controlBar.controller.setTrafficLayerVisible(checked)
                    }
                }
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
