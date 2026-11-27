import QtQuick
import QtQuick.Controls

Item {
    id: facilityList

    property var model
    property string selectedFacilityId: ""
    signal facilitySelected(string facilityId, var coordinate)
    property double currentTimeMs: Date.now()

    Timer {
        interval: 60000
        repeat: true
        running: facilityList.visible
        onTriggered: facilityList.currentTimeMs = Date.now()
    }

    Column {
        anchors.fill: parent
        spacing: 6

        Row {
            width: parent.width
            height: 22

            Label {
                width: parent.width - facilityCountLabel.width
                text: "Fintraffic facilities"
                color: "#173d40"
                font.bold: true
                font.pixelSize: 10
            }
            Label {
                id: facilityCountLabel
                text: facilityView.count + " facilities"
                color: "#9aa7a3"
                font.pixelSize: 8
            }
        }

        Label {
            visible: facilityView.count === 0
            width: parent.width
            height: 36
            text: "Fintraffic facilities will appear here"
            color: "#9aa7a3"
            font.pixelSize: 10
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        ListView {
            id: facilityView

            width: parent.width
            height: parent.height - 28
            clip: true
            model: facilityList.model

            delegate: Rectangle {
                required property string facilityId
                required property string name
                required property string facilityStatus
                required property int spacesAvailable
                required property int reportedCapacity
                required property var utilizationTime
                required property var position

                readonly property bool recentReport: {
                    if (!utilizationTime || spacesAvailable < 0 || reportedCapacity <= 0)
                        return false
                    const age = facilityList.currentTimeMs - utilizationTime.getTime()
                    return !isNaN(age)
                           && facilityList.model.isFacilityReportRecent(age)
                }

                width: facilityView.width
                height: 52
                color: facilityId === facilityList.selectedFacilityId ? "#f1f7f3" : "white"
                border.color: "#e7eeea"
                border.width: 1

                Rectangle {
                    width: 3
                    height: parent.height - 12
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    color: parent.recentReport ? "#3f8f87" : "#9aaba7"
                }

                Column {
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        text: name
                        color: "#173d40"
                        font.bold: true
                        font.pixelSize: 10
                    }
                    Label {
                        text: facilityStatus
                        color: "#879691"
                        font.pixelSize: 8
                    }
                }

                Label {
                    anchors.right: parent.right
                    anchors.rightMargin: 9
                    anchors.verticalCenter: parent.verticalCenter
                    text: parent.recentReport
                          ? spacesAvailable + " / " + reportedCapacity + " available"
                          : "No recent report"
                    color: parent.recentReport ? "#3f8f87" : "#879691"
                    font.bold: parent.recentReport
                    font.pixelSize: 8
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: facilityList.facilitySelected(facilityId, position)
                }
            }
        }
    }
}
