pragma Singleton

import QtQuick

// Colors and texts for the occupancy levels, shared by all views.
QtObject {
    // Index = OccupancyLevel (0 Unknown, 1 LikelyFree, 2 FillingUp, 3 LikelyFull),
    // same order as ParkingAreaListModel::LevelRole
    readonly property var colors: ["#9aaba7", "#3f8f87", "#e2a33a", "#d85a4e"]
    readonly property var texts: ["NO ESTIMATE", "LIKELY FREE", "FILLING UP", "LIKELY FULL"]

    function color(level) {
        return colors[level] !== undefined ? colors[level] : colors[0]
    }

    function text(level) {
        return texts[level] !== undefined ? texts[level] : texts[0]
    }
}
