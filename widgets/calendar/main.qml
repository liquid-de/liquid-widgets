// SPDX-License-Identifier: GPL-3.0-or-later
// Liquid Calendar: a macOS-style desktop widget. Left: today's events from Google Calendar (or
// the next few when today is free); right: this month with today circled in red.
import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami
import org.kde.liquidcalendar

PlasmoidItem {
    id: root

    property date now: new Date()
    // Without a linked account the left side only shows the "link your calendar" hint, and
    // nothing at all when that's switched off in Liquid Settings.
    readonly property bool showAgenda: calendarModel.linked || calendarModel.showLinkHint

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    CalendarModel {
        id: calendarModel
    }

    Timer {
        // Tick on the minute, so "today" and the red circle move at midnight.
        interval: 1000 * (60 - root.now.getSeconds())
        running: true
        onTriggered: {
            root.now = new Date();
            restart();
        }
    }

    // Right-click → Configure opens the widget's page in Liquid Settings.
    PlasmaCore.Action {
        id: configureAction
        text: i18n("Calendar Widget Settings…")
        icon.name: "configure"
        onTriggered: calendarModel.openSettings("widgets/calendar")
    }
    Component.onCompleted: Plasmoid.setInternalAction("configure", configureAction)

    fullRepresentation: Item {
        Layout.minimumWidth: root.showAgenda ? 290 : 150
        // Same height as the weather widget, so the two line up side by side.
        Layout.minimumHeight: 150
        Layout.preferredWidth: root.showAgenda ? 360 : 190
        Layout.preferredHeight: 170

        // Follow the colour scheme: a white card in light mode, a dark one in dark mode.
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.inherit: false

        Rectangle {
            id: card
            anchors.fill: parent
            anchors.margins: 6
            radius: 22
            color: Kirigami.Theme.backgroundColor
            border.width: 1
            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.08)
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: Qt.rgba(0, 0, 0, 0.35)
                shadowBlur: 0.6
                shadowVerticalOffset: 2
            }
        }

        RowLayout {
            anchors.fill: card
            anchors.margins: 14
            spacing: 14

            AgendaColumn {
                visible: root.showAgenda
                Layout.fillWidth: true
                Layout.fillHeight: true
                calendar: calendarModel
            }

            MonthGrid {
                Layout.preferredWidth: 160
                Layout.fillWidth: !root.showAgenda
                Layout.fillHeight: true
                calendar: calendarModel
                now: root.now
            }
        }
    }
}
