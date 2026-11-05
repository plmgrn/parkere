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
    property string selectedAreaId: ""
    signal areaClicked(string areaId)

    property geoCoordinate dragCoordinate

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

    function areaFillColor(level, selected) {
        var color = areaColor(level)
        return selected ? Qt.lighter(color, 1.15) : Qt.lighter(color, 1.7)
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
    center: QtPositioning.coordinate(61.4978, 23.7610)
    zoomLevel: 15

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
        model: map.areaModel

        delegate: MapPolygon {
            id: areaPolygon

            required property string areaId
            required property var path
            required property int level

            path: areaPolygon.path
            color: map.areaFillColor(areaPolygon.level,
                                     areaPolygon.areaId === map.selectedAreaId)
            border.color: map.areaColor(areaPolygon.level)
            border.width: areaPolygon.areaId === map.selectedAreaId ? 3 : 2
            opacity: 0.9
        }
    }

    MapItemView {
        model: map.areaModel

        delegate: MapQuickItem {
            id: areaMarker

            required property string areaId
            required property var center
            required property string name
            required property int level

            coordinate: areaMarker.center
            anchorPoint.x: marker.width / 2
            anchorPoint.y: marker.height
            z: areaMarker.areaId === map.selectedAreaId ? 3 : 2

            sourceItem: Rectangle {
                id: marker

                width: areaMarker.areaId === map.selectedAreaId ? 104 : 84
                height: areaMarker.areaId === map.selectedAreaId ? 30 : 24
                radius: 4
                color: map.areaColor(areaMarker.level)
                border.color: "white"
                border.width: 2

                Column {
                    anchors.centerIn: parent
                    spacing: 1

                    Text {
                        width: marker.width - 8
                        text: "P  " + areaMarker.name
                        color: "white"
                        font.bold: true
                        font.pixelSize: areaMarker.areaId === map.selectedAreaId ? 9 : 8
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        visible: areaMarker.areaId === map.selectedAreaId
                        text: "occupancy estimate"
                        color: "#eaf4f1"
                        font.pixelSize: 7
                        horizontalAlignment: Text.AlignHCenter
                        width: marker.width - 8
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: map.areaClicked(areaMarker.areaId)
                }
            }
        }
    }
}
