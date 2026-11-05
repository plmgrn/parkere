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

    property geoCoordinate dragCoordinate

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
}
