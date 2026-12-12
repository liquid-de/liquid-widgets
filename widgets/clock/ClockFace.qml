// SPDX-License-Identifier: GPL-3.0-or-later
// The lock screen clock (liquid-glass-theme login/glass/Clock.qml): the date, then the time in
// large glass numerals. `k` scales it; at 1 it's the lock screen's size on a 1600×1000 screen.
import QtQuick

Column {
    id: root

    property Item backdrop
    property real k: 1.0
    property date now: new Date()
    // The locale's long date without the year: "Thursday, December 10", "torstai 10. joulukuuta".
    readonly property string dateFormat: Qt.locale().dateFormat(Locale.LongFormat)
        .replace(/[\s,.\/-]*y+[\s,.\/年-]*/g, " ").replace(/^[\s,]+|[\s,]+$/g, "").replace(/\s{2,}/g, " ")
    readonly property bool use24h: Qt.locale().timeFormat(Locale.ShortFormat).toLowerCase().indexOf("a") < 0

    spacing: -8 * k

    // Unlike the lock screen, the desktop stays up across suspend and clock changes: check every
    // second and update when the minute changes, so it's never a minute behind after a resume.
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: {
            const t = new Date();
            if (t.getMinutes() !== root.now.getMinutes() || t.getHours() !== root.now.getHours()
                    || t.getDate() !== root.now.getDate()) {
                root.now = t;
            }
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        text: Qt.locale().toString(root.now, root.dateFormat)
        // translucent, so the wallpaper's colour shows through, as on macOS
        color: Qt.rgba(1, 1, 1, 0.55)
        font.family: "SF Pro Display"
        font.weight: Font.DemiBold
        font.pixelSize: 26 * root.k
    }

    GlassText {
        anchors.horizontalCenter: parent.horizontalCenter
        backdrop: root.backdrop
        // With nothing to show through (in a panel or a window), frosted white instead.
        fill: root.backdrop ? 0.14 : 0.8
        text: Qt.locale().toString(root.now, root.use24h ? "H:mm" : "h:mm")
        font.family: "SF Pro Rounded"
        font.weight: Font.Bold
        font.pixelSize: 150 * root.k
        font.letterSpacing: -2 * root.k
    }
}
