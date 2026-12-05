// SPDX-License-Identifier: GPL-3.0-or-later
// The widget's card: a gradient that looks like the sky (see skyFor() in common/weather.h),
// fading to the new one when the weather or the time of day changes.
import QtQuick

Rectangle {
    id: background

    property string sky: "clear-day"

    // [top, bottom] of each sky.
    // [top, bottom] of each sky. Clear day, clear night and fog are sampled from the iOS widgets;
    // the rest follow the same pattern: deep at the top, lighter towards the horizon.
    readonly property var skies: ({
        "clear-day": ["#094885", "#79a3c9"],
        "clear-night": ["#040517", "#2d3653"],
        "partly-cloudy-day": ["#2c5d8f", "#94b1cb"],
        "partly-cloudy-night": ["#0d1020", "#363e55"],
        "cloudy-day": ["#4f6377", "#9aa8b5"],
        "cloudy-night": ["#111419", "#363b45"],
        "fog": ["#c2c2b6", "#869292"],
        "fog-night": ["#2a2b2c", "#4a4d4f"],
        "rain": ["#34404f", "#6c7987"],
        "rain-night": ["#0e1117", "#2f3540"],
        "snow": ["#6d8194", "#b4c0cc"],
        "snow-night": ["#151b26", "#465063"],
        "storm": ["#14161d", "#3c414f"],
        "dawn": ["#1d3d72", "#d49a8c"],
        "dusk": ["#1a2257", "#c48585"]
    })
    readonly property var colors: skies[sky] || skies["clear-day"]

    property color topColor: colors[0]
    property color bottomColor: colors[1]
    Behavior on topColor { ColorAnimation { duration: 900; easing.type: Easing.InOutQuad } }
    Behavior on bottomColor { ColorAnimation { duration: 900; easing.type: Easing.InOutQuad } }

    radius: 22
    gradient: Gradient {
        GradientStop { position: 0; color: background.topColor }
        GradientStop { position: 1; color: background.bottomColor }
    }

    // A hairline edge, as on glass.
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.10)
    }
}
