import QtQuick
import QtLocation
import QtPositioning

MapView {
    id: mapView

    map.plugin: Plugin {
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
    map.activeMapType: map.supportedMapTypes[map.supportedMapTypes.length - 1]
    map.center: QtPositioning.coordinate(61.4978, 23.7610)
    map.zoomLevel: 15
}
