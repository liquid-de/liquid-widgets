// SPDX-License-Identifier: GPL-3.0-or-later
// The widget's right side: the month name in red, weekday letters and the days, with today in a
// red circle and a small dot under days that have events. Like the macOS widget it uses the full
// height: the month name sits at the top and the rows share the rest evenly.
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.liquidcalendar

Item {
    id: grid

    required property CalendarModel calendar
    required property date now

    readonly property color red: "#ff3b30"
    readonly property date month: new Date(now.getFullYear(), now.getMonth(), 1)
    readonly property int firstDay: Qt.locale().firstDayOfWeek % 7 // 0 = Sunday
    // The first day of the week on or before the 1st.
    readonly property date gridStart: {
        const offset = (month.getDay() - firstDay + 7) % 7;
        return new Date(month.getFullYear(), month.getMonth(), 1 - offset);
    }
    // Only the weeks this month needs (4 to 6).
    readonly property int weeks: {
        const days = new Date(month.getFullYear(), month.getMonth() + 1, 0).getDate();
        return Math.ceil(((month.getDay() - firstDay + 7) % 7 + days) / 7);
    }

    // Rows: the weekday letters plus the weeks, sharing the height under the month name.
    readonly property real cellWidth: width / 7
    readonly property real cellHeight: Math.max(14, (height - title.height - 4) / (weeks + 1))
    readonly property real fontSize: Math.max(10, Math.min(13, cellHeight * 0.62, cellWidth * 0.5))

    implicitWidth: 7 * 22
    implicitHeight: title.implicitHeight + 4 + 7 * 18

    Text {
        id: title
        x: (grid.cellWidth - dayMetrics.width) / 2
        width: grid.width - x
        text: grid.month.toLocaleDateString(Qt.locale(), "MMMM").toLocaleUpperCase()
        color: grid.red
        font.pixelSize: grid.fontSize - 1
        font.bold: true
        elide: Text.ElideRight
        TapHandler {
            cursorShape: Qt.PointingHandCursor
            onTapped: Qt.openUrlExternally("https://calendar.google.com/")
        }
    }
    // Lines the month name up with the left edge of the first column's numbers.
    TextMetrics {
        id: dayMetrics
        font.pixelSize: grid.fontSize
        text: "88"
    }

    Grid {
        y: title.height + 4
        columns: 7

        Repeater {
            model: 7
            delegate: Text {
                required property int index
                width: grid.cellWidth
                height: grid.cellHeight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: Qt.locale().dayName((grid.firstDay + index) % 7, Locale.NarrowFormat)
                color: Kirigami.Theme.disabledTextColor
                font.pixelSize: grid.fontSize - 1
                font.bold: true
            }
        }

        Repeater {
            model: grid.weeks * 7
            delegate: Item {
                id: cell
                required property int index
                readonly property date day: new Date(grid.gridStart.getFullYear(), grid.gridStart.getMonth(), grid.gridStart.getDate() + index)
                readonly property bool inMonth: day.getMonth() === grid.month.getMonth()
                readonly property bool today: day.toDateString() === grid.now.toDateString()
                readonly property bool busy: grid.calendar.revision >= 0 && grid.calendar.hasEvents(day)

                width: grid.cellWidth
                height: grid.cellHeight

                Rectangle {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height + 2, grid.fontSize * 1.75)
                    height: width
                    radius: width / 2
                    color: grid.red
                    visible: cell.today
                }
                Text {
                    id: number
                    anchors.centerIn: parent
                    text: cell.day.getDate()
                    visible: cell.inMonth
                    color: cell.today ? "white" : Kirigami.Theme.textColor
                    font.pixelSize: grid.fontSize
                    font.bold: cell.today
                }
                // Days with events: a small dot under the number.
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Math.min(number.y + number.height, parent.height - height)
                    width: 3
                    height: 3
                    radius: 1.5
                    color: Kirigami.Theme.disabledTextColor
                    visible: cell.busy && cell.inMonth && !cell.today
                }
            }
        }
    }
}
