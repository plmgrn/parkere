import QtQuick
import QtQuick.Controls

Item {
    id: detailsPanel

    property var area: null
    property var selectedTime: null
    signal closeRequested()
    signal saveRequested(string areaId)

    function areaValue(key, fallback) {
        if (detailsPanel.area && detailsPanel.area[key] !== undefined
                && detailsPanel.area[key] !== null
                && detailsPanel.area[key] !== "") {
            return detailsPanel.area[key]
        }
        return fallback
    }

    function levelName(level) {
        if (level === 1)
            return "LIKELY FREE"
        if (level === 2)
            return "FILLING UP"
        if (level === 3)
            return "LIKELY FULL"
        return "NO ESTIMATE"
    }

    function paymentTypeName(paymentType) {
        if (paymentType === 1)
            return "Parking disc"
        if (paymentType === 2)
            return "Free"
        return paymentType === 0 ? "Paid" : "Unknown"
    }

    function helsinkiParkingDetails() {
        const lines = []
        const description = detailsPanel.areaValue("helsinkiClassDescription", "")
        const type = detailsPanel.areaValue("helsinkiParkingType", "")
        const hours = detailsPanel.areaValue("helsinkiValidHours", "")
        const duration = detailsPanel.areaValue("helsinkiDuration", "")
        const permit = detailsPanel.areaValue("helsinkiResidentPermit", "")
        if (description)
            lines.push(description)
        if (type && type !== "0" && type !== "8" && type !== "9")
            lines.push("Type: " + type)
        if (hours)
            lines.push("Hours: " + hours)
        if (duration)
            lines.push("Duration: " + duration)
        if (permit)
            lines.push("Resident permit: " + permit)
        return lines.join("\n")
    }

    Rectangle {
        anchors.fill: parent
        radius: 5
        color: "white"
        border.color: "#dce5df"

        ScrollView {
            id: detailsScroll
            anchors.fill: parent
            anchors.margins: 16
            clip: true
            contentWidth: availableWidth

            Column {
                width: detailsScroll.availableWidth
                spacing: 10

                Row {
                    width: parent.width
                    height: 18

                    Label {
                        width: parent.width - 22
                        text: "PARKING AREA"
                        color: "#81908c"
                        font.pixelSize: 8
                        font.letterSpacing: 1
                    }

                    ToolButton {
                        width: 22
                        height: 22
                        text: "×"
                        font.pixelSize: 16
                        onClicked: detailsPanel.closeRequested()
                    }
                }

                Label {
                    width: parent.width
                    text: detailsPanel.areaValue("name", "Area name")
                    color: "#173d40"
                    font.bold: true
                    font.pixelSize: 17
                    elide: Text.ElideRight
                }

                Label {
                    width: parent.width
                    text: detailsPanel.areaValue("zone", "Zone")
                    color: "#81908c"
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }

                Rectangle {
                    width: parent.width
                    height: 52
                    radius: 4
                    color: "#f2f7f3"

                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 8

                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - occupancyValue.width - 8
                            spacing: 4

                            Label {
                                text: "CURRENT AVAILABILITY"
                                color: "#81908c"
                                font.pixelSize: 7
                            }
                            Label {
                                text: detailsPanel.levelName(
                                          detailsPanel.areaValue("level", 0))
                                color: "#55736e"
                                font.bold: true
                                font.pixelSize: 9
                            }
                        }

                        Label {
                            id: occupancyValue
                            anchors.verticalCenter: parent.verticalCenter
                            text: detailsPanel.areaValue("score", -1) < 0
                                  ? "--" : detailsPanel.areaValue("score", "--") + "%"
                            color: "#173d40"
                            font.bold: true
                            font.pixelSize: 18
                        }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Label {
                        width: (parent.width - 8) / 2
                        text: "Capacity\n"
                              + (detailsPanel.areaValue("capacity", -1) < 0
                                 ? "--"
                                 : detailsPanel.areaValue("capacity", "--"))
                        color: "#526764"
                        font.pixelSize: 9
                    }
                    Label {
                        width: (parent.width - 8) / 2
                        text: "Payment status at selected time\n"
                              + detailsPanel.paymentTypeName(
                                    detailsPanel.areaValue("paymentType", 3))
                        color: "#526764"
                        font.pixelSize: 9
                    }
                }

                Label {
                    width: parent.width
                    text: detailsPanel.areaValue("paymentSchedule", "No schedule provided")
                    color: "#526764"
                    font.pixelSize: 8
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    visible: text !== ""
                    text: detailsPanel.helsinkiParkingDetails()
                    color: "#526764"
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: "#e5ece8"
                }

                Label {
                    text: "Daily outlook"
                    color: "#173d40"
                    font.bold: true
                    font.pixelSize: 11
                }

                Label {
                    text: detailsPanel.selectedTime
                          ? Qt.formatDateTime(detailsPanel.selectedTime,
                                              "dd.MM.yyyy HH:mm")
                          : "Select a date and time"
                    color: "#81908c"
                    font.pixelSize: 9
                }

                Item {
                    width: parent.width
                    height: 112

                    Canvas {
                        anchors.fill: parent

                        onPaint: {
                            var context = getContext("2d")
                            context.reset()
                            context.strokeStyle = "#e5ece8"
                            context.lineWidth = 1
                            for (var row = 1; row < 4; ++row) {
                                var y = row * height / 4
                                context.beginPath()
                                context.moveTo(0, y)
                                context.lineTo(width, y)
                                context.stroke()
                            }
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        text: "Chart data will appear here"
                        color: "#9aa7a3"
                        font.pixelSize: 9
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Label {
                        width: (parent.width - 8) / 2
                        text: "Traffic\n--"
                        color: "#526764"
                        font.pixelSize: 9
                    }
                    Label {
                        width: (parent.width - 8) / 2
                        text: "Precipitation\n--"
                        color: "#526764"
                        font.pixelSize: 9
                    }
                }

                Item {
                    width: parent.width
                    height: 1
                }

                Button {
                    width: parent.width
                    height: 34
                    text: "Save place"
                    palette.buttonText: "black"
                    enabled: detailsPanel.area !== null
                    onClicked: detailsPanel.saveRequested(
                                   detailsPanel.areaValue("areaId", ""))
                }
            }
        }
    }
}
