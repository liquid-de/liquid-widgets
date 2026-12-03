// SPDX-License-Identifier: GPL-3.0-or-later
// The widget's left side: events with a coloured bar, title and time. Today's events, or the
// next few (with day headings) when today is free; the "link your calendar" hint when no
// Google account is linked.
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.liquidcalendar

Item {
    id: column

    required property CalendarModel calendar
    // Today: at most this many rows, then "N more". Upcoming: as many as the setting asks for.
    readonly property int maxToday: 3
    readonly property int spacing: 6
    readonly property real rowHeight: titleMetrics.height + timeMetrics.height
    readonly property real headingHeight: dayMetrics.height + 4

    // Height of the first n events, with or without day headings, plus the "N more" line.
    function heightFor(n, headings) {
        let h = n * rowHeight + Math.max(0, n - 1) * spacing;
        if (headings) {
            for (let i = 0; i < n; ++i) {
                if (calendar.agenda[i].showDay)
                    h += headingHeight;
            }
        }
        if (n < calendar.agenda.length)
            h += spacing + moreMetrics.height;
        return h;
    }
    // As many events as fit without cutting one off; the rest become "N more".
    readonly property int count: {
        let n = Math.min(calendar.upcoming ? calendar.agenda.length : maxToday, calendar.agenda.length);
        while (n > 1 && heightFor(n, false) > height)
            --n;
        return n;
    }
    // Upcoming events that don't fit with day headings put the day in the time line instead:
    // "Mon · 14.00–15.00".
    readonly property bool compact: calendar.upcoming && heightFor(count, true) > height
    readonly property var shown: calendar.agenda.slice(0, count)
    readonly property int hidden: calendar.agenda.length - shown.length

    FontMetrics {
        id: titleMetrics
        font.pixelSize: 13
        font.bold: true
    }
    FontMetrics {
        id: timeMetrics
        font.pixelSize: 12
    }
    FontMetrics {
        id: dayMetrics
        font.pixelSize: 10
        font.bold: true
    }
    FontMetrics {
        id: moreMetrics
        font.pixelSize: 11
    }

    clip: true

    // --- Not linked ---
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: !column.calendar.linked
        spacing: 8

        Text {
            Layout.fillWidth: true
            text: column.calendar.configured
                ? i18n("Link your Google Calendar to see your events here.")
                : i18n("Google Calendar isn't set up in this build.")
            wrapMode: Text.WordWrap
            color: Kirigami.Theme.disabledTextColor
            font.pixelSize: 12
        }
        Text {
            visible: column.calendar.configured
            text: column.calendar.linking ? i18n("Waiting for the browser…") : i18n("Link Google Calendar…")
            color: "#0a84ff"
            font.pixelSize: 12
            font.bold: true
            MouseArea {
                anchors.fill: parent
                anchors.margins: -4
                cursorShape: Qt.PointingHandCursor
                onClicked: column.calendar.openSettings("internet-accounts")
            }
        }
    }

    // --- Linked, nothing coming up ---
    Text {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        visible: column.calendar.linked && column.calendar.agenda.length === 0
        text: i18n("No upcoming events")
        wrapMode: Text.WordWrap
        color: Kirigami.Theme.disabledTextColor
        font.pixelSize: 12
    }

    // --- Events ---
    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        visible: column.calendar.linked && column.calendar.agenda.length > 0
        spacing: column.spacing

        Repeater {
            model: column.shown
            delegate: ColumnLayout {
                id: entry
                required property var modelData
                Layout.fillWidth: true
                spacing: 4

                Text {
                    visible: entry.modelData.showDay && !column.compact
                    Layout.fillWidth: true
                    text: entry.modelData.day.toLocaleUpperCase()
                    color: Kirigami.Theme.disabledTextColor
                    font.pixelSize: 10
                    font.bold: true
                    elide: Text.ElideRight
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        Layout.fillHeight: true
                        Layout.preferredWidth: 3
                        radius: 1.5
                        color: entry.modelData.color
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            text: entry.modelData.title
                            color: Kirigami.Theme.textColor
                            font.pixelSize: 13
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: column.compact ? entry.modelData.shortDay + " · " + entry.modelData.time : entry.modelData.time
                            color: Kirigami.Theme.disabledTextColor
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                }

                TapHandler {
                    enabled: entry.modelData.link !== ""
                    cursorShape: Qt.PointingHandCursor
                    onTapped: Qt.openUrlExternally(entry.modelData.link)
                }
            }
        }

        Text {
            visible: column.hidden > 0
            text: i18np("%1 more event", "%1 more events", column.hidden)
            color: Kirigami.Theme.disabledTextColor
            font.pixelSize: 11
        }
    }
}
