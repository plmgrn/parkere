import QtQuick
import QtLocation
import QtPositioning

// A simplified version of Qt's MapView.
// MapView pans with Map.pan(), which takes whole pixels, so the fraction of a
// pixel is lost on every mouse move (for example with display scaling) and the
// map lags behind the cursor. Here the coordinate under the cursor is kept
// under the cursor instead, so the map follows the mouse exactly.
Map {
    id: map

    property var areaModel
    property var facilityModel
    property string sourceMode: "all"
    property var trafficStationModel
    property bool trafficLayerVisible: true
    property string selectedAreaId: ""
    property double currentTimeMs: Date.now()
    property geoCoordinate mapCenter: QtPositioning.coordinate(60.1699, 24.9384)
    property geoCoordinate focusedCenter: mapCenter
    signal areaClicked(string areaId, var coordinate)
    signal facilityClicked(string facilityId, var coordinate)

    property geoCoordinate dragCoordinate

    onMapCenterChanged: focusedCenter = mapCenter

    Timer {
        interval: 60000
        repeat: true
        running: true
        onTriggered: map.currentTimeMs = Date.now()
    }

    /**
     * @brief Gets the display color for an occupancy level.
     * @param level The occupancy-level value.
     * @return The corresponding color.
     */
    function areaColor(level) {
        switch (level) {
        case 1:
            return "#3f8f87"
        case 2:
            return "#e2a33a"
        case 3:
            return "#d85a4e"
        default:
            return "#9aaba7"
        }
    }

    /**
     * @brief Gets the fill color for a selected or unselected area.
     * @param level The occupancy-level value.
     * @param selected Whether the area is selected.
     * @return A lightened occupancy color.
     */
    function areaFillColor(level, selected) {
        var color = areaColor(level)
        return selected ? Qt.lighter(color, 1.15) : Qt.lighter(color, 1.7)
    }

    function focusOnCoordinate(coordinate) {
        focusedCenter = coordinate
        zoomLevel = Math.max(zoomLevel, 17)
    }

    //todo: move this occupancy calculation into the math module
    /**
     * @brief Classifies facility occupancy from its latest report.
     * @param spacesAvailable The reported number of available spaces.
     * @param capacity The reported facility capacity.
     * @param recentReport Whether the report is recent and valid.
     * @return The occupancy level from 0 (unknown) through 3.
     * @note Classification thresholds are 50% and 80% occupancy.
     */
    function facilityLevel(spacesAvailable, capacity, recentReport) {
        if (!recentReport || capacity <= 0)
            return 0

        var occupancy = 100 * (capacity - spacesAvailable) / capacity
        if (occupancy < 50)
            return 1
        if (occupancy < 80)
            return 2
        return 3
    }

    plugin: Plugin {
        name: "osm"

        PluginParameter {
            name: "osm.useragent"
            value: "Parkere/0.1 (TUNI COMP.SE.110)"
        }
        PluginParameter {
            name: "osm.mapping.custom.host"
            value: "https://tile.openstreetmap.org/"
        }
        PluginParameter {
            name: "osm.mapping.custom.mapcopyright"
            value: "© OpenStreetMap contributors"
        }
    }

    // The last supported type is CustomMap, which uses the custom host above
    // and avoids the Thunderforest "API Key Required" watermark
    activeMapType: supportedMapTypes[supportedMapTypes.length - 1]
    center: map.focusedCenter
    zoomLevel: 14

    /**
     * @brief Changes zoom while keeping the map coordinate under a point fixed.
     * @param newZoomLevel The requested map zoom level.
     * @param position The viewport position to keep aligned.
     * @return Nothing.
     */
    function setZoomAt(newZoomLevel, position) {
        const coordinate = map.toCoordinate(position, false)
        map.zoomLevel = Math.max(map.minimumZoomLevel,
                                 Math.min(map.maximumZoomLevel, newZoomLevel))
        map.alignCoordinateToPoint(coordinate, position)
    }

    DragHandler {
        id: drag

        target: null
        onActiveChanged: {
            if (active)
                map.dragCoordinate = map.toCoordinate(drag.centroid.position, false)
        }
        onCentroidChanged: {
            if (active)
                map.alignCoordinateToPoint(map.dragCoordinate, drag.centroid.position)
        }
    }

    WheelHandler {
        id: wheel

        acceptedDevices: PointerDevice.Mouse
        onWheel: (event) => map.setZoomAt(map.zoomLevel + event.angleDelta.y / 120,
                                          wheel.point.position)
    }

    // Touchpad and touch screen zoom
    PinchHandler {
        id: pinch

        target: null
        onScaleChanged: (delta) => map.setZoomAt(map.zoomLevel + Math.log2(delta),
                                                 pinch.centroid.position)
    }

    MapItemView {
        model: map.sourceMode === "facilities" ? null : map.areaModel

        delegate: MapPolygon {
            id: areaPolygon

            required property string areaId
            required property var polygonPath
            required property var center
            required property int level

            path: areaPolygon.polygonPath

            TapHandler {
                onTapped: map.areaClicked(areaPolygon.areaId, areaPolygon.center)
            }

            color: map.areaFillColor(areaPolygon.level,
                                     areaPolygon.areaId === map.selectedAreaId)
            border.color: map.areaColor(areaPolygon.level)
            border.width: areaPolygon.areaId === map.selectedAreaId ? 3 : 2
            opacity: 0.9
        }
    }

    MapItemView {
        model: map.sourceMode === "areas" ? null : map.facilityModel

        delegate: MapQuickItem {
            id: facilityMarker

            required property string facilityId
            required property var position
            required property int spacesAvailable
            required property int reportedCapacity
            required property var utilizationTime
            readonly property bool recentReport: {
                if (!utilizationTime || spacesAvailable < 0 || reportedCapacity <= 0)
                    return false
                const age = map.currentTimeMs - utilizationTime.getTime()
                return !isNaN(age) && age >= -300000 && age <= 900000
            }
            readonly property int level: map.facilityLevel(
                                             spacesAvailable, reportedCapacity, recentReport)
            coordinate: position
            anchorPoint.x: facilityBadge.width / 2
            anchorPoint.y: facilityBadge.height / 2
            z: 5

            sourceItem: Rectangle {
                id: facilityBadge
                width: 26
                height: 26
                radius: 5
                color: map.areaFillColor(facilityMarker.level,
                                         facilityMarker.facilityId === map.selectedAreaId)
                border.color: facilityMarker.facilityId === map.selectedAreaId
                              ? "#d28a24" : map.areaColor(facilityMarker.level)
                border.width: facilityMarker.facilityId === map.selectedAreaId ? 3 : 2

                Text {
                    anchors.centerIn: parent
                    text: "P"
                    font.bold: true
                    font.pixelSize: 14
                    color: map.areaColor(facilityMarker.level)
                }
                TapHandler {
                    onTapped: map.facilityClicked(facilityMarker.facilityId,
                                                  facilityMarker.position)
                }
            }
        }
    }

    MapItemView {
        model: map.trafficLayerVisible ? map.trafficStationModel : null

        delegate: MapQuickItem {
            id: stationMarker

            required property string stationId
            required property var position
            required property int volume

            coordinate: stationMarker.position
            anchorPoint.x: stationBadge.width / 2
            anchorPoint.y: stationBadge.height / 2
            z: 4

            sourceItem: Rectangle {
                id: stationBadge

                width: stationMarker.volume >= 1000 ? 62 : 52
                height: 20
                radius: 10
                color: "white"
                border.color: "#8da09b"
                border.width: 1

                Row {
                    anchors.centerIn: parent
                    spacing: 3

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 9
                        height: 9
                        radius: 2
                        color: "#55736e"

                        Rectangle {
                            anchors.centerIn: parent
                            width: 3
                            height: 5
                            radius: 1
                            color: "white"
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: stationMarker.volume
                        color: "#173d40"
                        font.bold: true
                        font.pixelSize: 7
                    }
                }
            }
        }
    }

}
