// SPDX-License-Identifier: GPL-3.0-or-later
// From liquid-glass-theme login/glass/GlassText.qml (the lock screen clock); keep the two alike.
// Changed here: the shadow is rebuilt when the text changes (see below).
// Text made of Liquid Glass, like the macOS Tahoe lock clock: the letters are a clear, slightly
// brightened lens over the backdrop, with a light rim that catches the light at the top left and,
// more faintly, the bottom right, and a soft shadow under them. Used for the big clock.
//
// Each layered Text below is used by one effect only: a layer that is also the source of a
// padded (shadow/blur) MultiEffect gets misplaced when another effect uses it as a mask.
import QtQuick
import QtQuick.Effects

Item {
    id: root

    property Item backdrop
    property alias text: shape.text
    property alias font: shape.font
    // white mixed into the letters, and how bright the lit edges are
    property real fill: 0.14
    property real rim: 0.55
    // width of the lit edge, in pixels (about 1 px, like macOS)
    property real edge: 1.0

    // Layers are drawn at twice the size and filtered down, so the masks and the 1-2 px rims
    // keep smooth (antialiased) edges instead of stair steps.
    readonly property size layerSize: Qt.size(Math.ceil(width * 2), Math.ceil(height * 2))

    implicitWidth: shape.implicitWidth
    implicitHeight: shape.implicitHeight

    component Glyphs: Text {
        anchors.fill: parent
        text: root.text
        font: root.font
        horizontalAlignment: Text.AlignHCenter
        renderType: Text.QtRendering
        color: "white"
        layer.smooth: true
        layer.textureSize: root.layerSize
    }
    // The letters moved by (dx, dy), as a hidden layer to cut with.
    component Shifted: Item {
        property real dx
        property real dy
        anchors.fill: parent
        visible: false
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: root.layerSize
        Glyphs { anchors.fill: undefined; x: parent.dx; y: parent.dy; width: parent.width; height: parent.height }
    }

    // the mask for the glass body
    Text {
        id: shape
        anchors.fill: parent
        visible: false
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: root.layerSize
        color: "white"
        horizontalAlignment: Text.AlignHCenter
        renderType: Text.QtRendering
    }

    // soft shadow under the letters (the glass covers the letters themselves). Just a blurred
    // copy, at the layer's normal size: a padded effect on a supersampled layer is misplaced.
    // A padded MultiEffect also keeps its first padding when its source changes size, which
    // left the shadow stretched off to the side once the time changed: so it's built again
    // whenever the text changes.
    Loader {
        id: shadow
        anchors.fill: parent
        sourceComponent: Item {
            Glyphs {
                id: shadowShape
                visible: false
                layer.enabled: true
                layer.textureSize: Qt.size(Math.ceil(width), Math.ceil(height))
                color: "black"
            }
            MultiEffect {
                anchors.fill: parent
                anchors.topMargin: 2
                anchors.bottomMargin: -2
                source: shadowShape
                blurEnabled: true
                blur: 0.6
                blurMax: 16
                opacity: 0.22
            }
        }
    }
    Connections {
        target: shape
        function onTextChanged() {
            shadow.active = false;
            shadow.active = true;
        }
    }

    // the body: the backdrop through the letters, barely blurred, a little brighter
    GlassMaterial {
        anchors.fill: parent
        backdrop: root.backdrop
        mask: shape
        blurMax: 16
        blur: 0.7
        saturation: 0.3
        brightness: 0.16
    }
    Glyphs { color: Qt.rgba(1, 1, 1, root.fill) }

    // lit edges: the letters minus themselves moved down-right leaves their top-left edges;
    // moved up-left, their bottom-right edges
    Glyphs { id: litSource; visible: false; layer.enabled: true }
    Shifted { id: downRight; dx: root.edge; dy: root.edge }
    MultiEffect {
        anchors.fill: parent
        source: litSource
        maskEnabled: true
        maskSource: downRight
        maskInverted: true
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        opacity: root.rim
    }
    Glyphs { id: litSource2; visible: false; layer.enabled: true }
    Shifted { id: upLeft; dx: -root.edge; dy: -root.edge }
    MultiEffect {
        anchors.fill: parent
        source: litSource2
        maskEnabled: true
        maskSource: upLeft
        maskInverted: true
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        opacity: root.rim * 0.4
    }
    // a faint rim all round, so straight edges facing away from the light still read as glass
    Glyphs { id: rimSource; visible: false; layer.enabled: true; style: Text.Outline; styleColor: "white"; color: "transparent" }
    Item {
        id: rimMask
        anchors.fill: parent
        visible: false
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: root.layerSize
        Glyphs {}
    }
    MultiEffect {
        anchors.fill: parent
        source: rimSource
        maskEnabled: true
        maskSource: rimMask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        opacity: 0.10
    }
}
