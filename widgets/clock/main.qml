// SPDX-License-Identifier: GPL-3.0-or-later
// Liquid Clock: the lock screen's clock on the desktop. The date, and the time in large Liquid
// Glass numerals that show the wallpaper through them. Resize the widget to make it bigger.
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    // What the glass shows through: the desktop's wallpaper. There's none in a panel or in
    // plasmawindowed, and the numerals are then frosted white.
    readonly property Item wallpaper: Plasmoid.containment
        ? Plasmoid.containment.wallpaperGraphicsObject as Item : null

    fullRepresentation: Item {
        // Size of the clock at k = 1, with room for the widest time and a long date.
        readonly property size base: Qt.size(420, 205)

        Layout.minimumWidth: base.width * 0.4
        Layout.minimumHeight: base.height * 0.4
        Layout.preferredWidth: base.width
        Layout.preferredHeight: base.height

        ClockFace {
            anchors.centerIn: parent
            backdrop: root.wallpaper
            k: Math.min(parent.width / parent.base.width, parent.height / parent.base.height)
        }
    }
}
