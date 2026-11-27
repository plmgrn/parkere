import QtQuick
import QtQuick.Controls

Rectangle {
    id: panel

    property var facility: ({})
    required property var facilityModel
    property double now: Date.now()
    signal closeRequested()
    onVisibleChanged: if (visible) now = Date.now()

    /**
     * @brief Gets the age of the latest availability reading.
     * @return The reading age in milliseconds, or NaN if unavailable.
     * @note A negative age means the timestamp is in the future.
     */
    function readingAge() {
        if (!facility.utilizationTime || facility.spacesAvailable === undefined
                || facility.spacesAvailable < 0)
            return NaN
        return now - facility.utilizationTime.getTime()
    }

    /**
     * @brief Gets a label describing the availability reading.
     * @return A status label based on reading age and reported capacity.
     */
    function readingLabel() {
        const age = readingAge()
        if (isNaN(age))
            return "No reported availability"
        if (!panel.facilityModel.isFacilityReportRecent(age))
            return "OUTDATED OR INVALID READING"
        if (facility.reportedCapacity <= 0)
            return "REPORTED CAPACITY UNAVAILABLE"
        return "RECENT REPORTED AVAILABILITY"
    }

    /**
     * @brief Converts a facility status code to a display label.
     * @param status The facility status code.
     * @return The corresponding label, or the supplied status / "Unknown".
     */
    function statusName(status) {
        switch (status) {
        case "IN_OPERATION": return "In operation"
        case "TEMPORARILY_CLOSED": return "Temporarily closed"
        case "EXCEPTIONAL_SITUATION": return "Exceptional situation"
        case "INACTIVE": return "Inactive"
        default: return status || "Unknown"
        }
    }

    Timer {
        interval: 60000
        running: panel.visible
        repeat: true
        onTriggered: panel.now = Date.now()
    }

    radius: 5
    color: "white"
    border.color: "#dce5df"

    Column {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        Row {
            width: parent.width
            Label {
                width: parent.width - 22
                text: "PARKING FACILITY"
                color: "#81908c"
                font.pixelSize: 8
                font.letterSpacing: 1
            }
            ToolButton {
                width: 22
                height: 22
                text: "×"
                onClicked: panel.closeRequested()
            }
        }
        Label {
            width: parent.width
            text: panel.facility.name || ""
            color: "#173d40"
            font.bold: true
            font.pixelSize: 17
            wrapMode: Text.Wrap
        }
        Label {
            text: "Source: Fintraffic"
            color: "#526764"
            font.pixelSize: 10
        }
        Rectangle {
            width: parent.width
            height: 60
            radius: 4
            color: "#f2f7f3"
            Column {
                anchors.centerIn: parent
                spacing: 4
                Label {
                    text: panel.readingLabel()
                    color: "#55736e"
                    font.bold: true
                    font.pixelSize: 9
                }
                Label {
                    text: isNaN(panel.readingAge()) ? "--"
                          : panel.facility.spacesAvailable + " / "
                            + panel.facility.reportedCapacity + " spaces available"
                    color: "#173d40"
                    font.bold: true
                    font.pixelSize: 15
                }
            }
        }
        Label {
            text: isNaN(panel.readingAge()) ? "Update time: unavailable"
                  : "Reported: " + Qt.formatDateTime(panel.facility.utilizationTime,
                                                     "dd.MM.yyyy HH:mm")
            color: "#526764"
            font.pixelSize: 10
        }
        Label {
            text: "Facility capacity: " + (panel.facility.capacity >= 0
                                          ? panel.facility.capacity : "unknown")
            color: "#526764"
            font.pixelSize: 10
        }
        Label {
            text: "Status: " + panel.statusName(panel.facility.facilityStatus)
                  + (panel.facility.openNow === true ? " · reported open"
                     : panel.facility.openNow === false ? " · reported closed" : "")
            color: "#526764"
            font.pixelSize: 10
            width: parent.width
            wrapMode: Text.Wrap
        }
        Label {
            width: parent.width
            text: "The latest park-and-ride report is separate from the selected time."
            color: "#81908c"
            font.pixelSize: 9
            wrapMode: Text.Wrap
        }
    }
}
