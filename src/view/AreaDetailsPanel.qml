import QtQuick
import QtQuick.Controls

Item {
    id: detailsPanel

    property var area: null
    signal closeRequested()

    /**
     * @brief Returns a populated area field or its fallback value.
     * @param key The field name to read from the selected area.
     * @param fallback The value to return when the field is empty or missing.
     * @return The field value or fallback.
     */
    function areaValue(key, fallback) {
        if (detailsPanel.area && detailsPanel.area[key] !== undefined
                && detailsPanel.area[key] !== null
                && detailsPanel.area[key] !== "") {
            return detailsPanel.area[key]
        }
        return fallback
    }

    /**
     * @brief Converts an occupancy level to its display label.
     * @param level The occupancy-level value.
     * @return The corresponding label, or "NO ESTIMATE".
     * @policy Display levels come from ScoreLevelPolicy through the API.
     */
    function levelName(level) {
        if (level === 1)
            return "LIKELY FREE"
        if (level === 2)
            return "FILLING UP"
        if (level === 3)
            return "LIKELY FULL"
        return "NO ESTIMATE"
    }

    /**
     * @brief Converts a payment-type value to its display label.
     * @param paymentType The payment-type value.
     * @return The corresponding payment label, or "Unknown".
     */
    function paymentTypeName(paymentType) {
        if (paymentType === 1)
            return "Parking disc"
        if (paymentType === 2)
            return "Free"
        return paymentType === 0 ? "Paid" : "Unknown"
    }

    function parkingRuleName() {
        const parkingClass = Number(detailsPanel.areaValue("helsinkiParkingClass", -1))
        if (parkingClass === 1 || parkingClass === 2)
            return "Free parking"
        if ((parkingClass >= 3 && parkingClass <= 7) || parkingClass === 10)
            return "Payment required"
        if (parkingClass === 8)
            return "Parking disc required"
        if (parkingClass === 9)
            return "Outside prohibition hours"
        if (parkingClass === 11)
            return "Pickup / drop-off permit"
        return detailsPanel.paymentTypeName(detailsPanel.areaValue("paymentType", 3))
    }

    /**
     * @brief Formats the available Helsinki parking details.
     * @return Non-empty details joined with newline separators.
     * @note Generic parking-type codes 0, 8, and 9 are omitted.
     */
    function helsinkiParkingDetails() {
        const lines = []
        const description = detailsPanel.areaValue("helsinkiClassDescription", "")
        const type = detailsPanel.areaValue("helsinkiParkingType", "")
        const permit = detailsPanel.areaValue("helsinkiResidentPermit", "")
        if (description)
            lines.push(description)
        if (type && type !== "0" && type !== "8" && type !== "9")
            lines.push("Type: " + type)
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
                    visible: detailsPanel.areaValue("zone", "") !== ""
                    text: detailsPanel.areaValue("zone", "")
                    color: "#81908c"
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        width: (parent.width - 8) / 2
                        height: 58
                        radius: 4
                        color: "#f2f7f3"

                        Column {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5

                            Label {
                                text: "PARKING RULE"
                                color: "#81908c"
                                font.pixelSize: 7
                            }
                            Label {
                                width: parent.width
                                text: detailsPanel.parkingRuleName()
                                color: "#55736e"
                                font.bold: true
                                font.pixelSize: 9
                                wrapMode: Text.Wrap
                            }
                        }
                    }

                    Rectangle {
                        width: (parent.width - 8) / 2
                        height: 58
                        radius: 4
                        color: "#f2f7f3"

                        Column {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5

                            Label {
                                text: "MAX CAPACITY"
                                color: "#81908c"
                                font.pixelSize: 7
                            }
                            Label {
                                width: parent.width
                                text: detailsPanel.areaValue("capacity", -1) < 0
                                      ? "Not provided"
                                      : detailsPanel.areaValue("capacity", "--")
                                color: "#55736e"
                                font.bold: true
                                font.pixelSize: 9
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }

                Column {
                    width: parent.width
                    spacing: 5

                    Label {
                        text: "MAXIMUM STAY"
                        color: "#81908c"
                        font.pixelSize: 7
                    }
                    Label {
                        width: parent.width
                        text: detailsPanel.areaValue("maximumStay", "") || "Not provided"
                        color: "#526764"
                        font.pixelSize: 9
                        wrapMode: Text.Wrap
                    }
                }

                Label {
                    text: "PARKING RESTRICTIONS & TIMES"
                    color: "#81908c"
                    font.bold: true
                    font.pixelSize: 8
                }

                Label {
                    width: parent.width
                    visible: detailsPanel.areaValue("paymentSchedule", "") !== ""
                             && detailsPanel.areaValue("paymentSchedule", "")
                                    !== "No payment schedule listed"
                    text: detailsPanel.areaValue("paymentSchedule", "")
                    color: "#526764"
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    visible: detailsPanel.areaValue("helsinkiValidHours", "") !== ""
                    text: (Number(detailsPanel.areaValue("helsinkiParkingClass", -1)) === 8
                           ? "Parking-disc hours: " : "Valid hours: ")
                          + detailsPanel.areaValue("helsinkiValidHours", "")
                    color: "#526764"
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    visible: detailsPanel.helsinkiParkingDetails() !== ""
                    text: detailsPanel.helsinkiParkingDetails()
                    color: "#526764"
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    visible: (detailsPanel.areaValue("paymentSchedule", "") === ""
                              || detailsPanel.areaValue("paymentSchedule", "")
                                     === "No payment schedule listed")
                             && detailsPanel.areaValue("helsinkiValidHours", "") === ""
                    text: "No schedule or hours provided"
                    color: "#81908c"
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: "#e5ece8"
                }

                Rectangle {
                    width: parent.width
                    height: 58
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
                                text: "AVAILABILITY ESTIMATE"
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

                Item {
                    width: parent.width
                    height: 1
                }
            }
        }
    }
}
