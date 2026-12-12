// SPDX-License-Identifier: GPL-3.0-or-later
// From liquid-glass-theme login/glass/GlassMaterial.qml (the lock screen clock); keep the two alike.
// Changed here: a widget is moved into the desktop after it's created and when it's dragged, so
// the ancestors to watch are found again whenever one of them gets a new parent.
// The Liquid Glass material drawn in QML, for screens the liquidglass KWin effect can't reach
// (login, lock screen, splash): whatever `backdrop` shows under this item, blurred, brightened
// and cut to the shape of `mask` (a hidden, layer-enabled item the size of this one).
import QtQuick
import QtQuick.Effects

Item {
    id: root

    property Item backdrop
    property Item mask
    property real blur: 1.0
    property int blurMax: 64
    property real saturation: 0.35
    property real brightness: 0.06
    readonly property int pad: blurMax

    // Where this item sits on the backdrop. Recomputed when this item or any ancestor moves,
    // so the glass keeps showing what's behind it while a layout settles or the field shakes.
    property point origin: Qt.point(0, 0)
    function updateOrigin() {
        if (!backdrop || !visible) {
            return;
        }
        const p = root.mapToItem(backdrop, 0, 0);
        if (p.x !== origin.x || p.y !== origin.y) {
            origin = p;
        }
    }
    property var watched: []
    function unwatchAncestors() {
        for (const item of watched) {
            if (!item || !item.xChanged) {
                continue; // destroyed since
            }
            item.xChanged.disconnect(updateOrigin);
            item.yChanged.disconnect(updateOrigin);
            item.parentChanged.disconnect(watchAncestors);
        }
        watched = [];
    }
    function watchAncestors() {
        unwatchAncestors();
        const items = [];
        for (let item = root; item; item = item.parent) {
            item.xChanged.connect(updateOrigin);
            item.yChanged.connect(updateOrigin);
            item.parentChanged.connect(watchAncestors);
            items.push(item);
            if (item === backdrop) {
                break;
            }
        }
        watched = items;
        updateOrigin();
    }
    Component.onCompleted: watchAncestors()
    Component.onDestruction: unwatchAncestors()
    onBackdropChanged: watchAncestors()
    onVisibleChanged: updateOrigin()
    onWidthChanged: updateOrigin()
    onHeightChanged: updateOrigin()

    ShaderEffectSource {
        id: snap
        visible: false
        sourceItem: root.backdrop
        live: true
        width: Math.ceil(root.width) + 2 * root.pad
        height: Math.ceil(root.height) + 2 * root.pad
        sourceRect: Qt.rect(root.origin.x - root.pad, root.origin.y - root.pad, width, height)
    }

    Item {
        id: body
        anchors.fill: parent
        visible: false
        layer.enabled: true
        layer.smooth: true
        MultiEffect {
            x: -root.pad
            y: -root.pad
            width: snap.width
            height: snap.height
            source: snap
            blurEnabled: true
            blur: root.blur
            blurMax: root.blurMax
            saturation: root.saturation
            brightness: root.brightness
        }
    }

    MultiEffect {
        anchors.fill: parent
        source: body
        maskEnabled: root.mask !== null
        maskSource: root.mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
    }
}
