// SPDX-License-Identifier: GPL-3.0-or-later
// Parsing Google Calendar's events.list responses.
#include "calendarevent.h"

#include <QFile>
#include <QJsonDocument>
#include <QTest>

class GoogleParseTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void parse()
    {
        QFile file(QStringLiteral(DATA_DIR "/google-events.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QList<CalendarEvent> events = parseGoogleEvents(QJsonDocument::fromJson(file.readAll()).object(),
                                                              QStringLiteral("me@example.com"), QStringLiteral("#9fe1e7"));
        // Cancelled and declined events are left out.
        QCOMPARE(events.size(), 3);

        const CalendarEvent &bike = events[0];
        QCOMPARE(bike.title, QStringLiteral("Bicycle tune-up"));
        QVERIFY(!bike.allDay);
        QCOMPARE(bike.start, QDateTime::fromString(QStringLiteral("2026-12-03T13:30:00+02:00"), Qt::ISODate));
        QCOMPARE(bike.end, QDateTime::fromString(QStringLiteral("2026-12-03T14:15:00+02:00"), Qt::ISODate));
        QCOMPARE(bike.color, QStringLiteral("#9fe1e7")); // the calendar's colour
        QCOMPARE(bike.link, QStringLiteral("https://www.google.com/calendar/event?eid=abc"));
        QCOMPARE(bike.calendarId, QStringLiteral("me@example.com"));

        const CalendarEvent &club = events[1];
        QCOMPARE(club.color, QStringLiteral("#e67c73")); // colorId 4

        const CalendarEvent &holiday = events[2];
        QVERIFY(holiday.allDay);
        QCOMPARE(holiday.start, QDate(2026, 12, 6).startOfDay());
        QCOMPARE(holiday.end, QDate(2026, 12, 8).startOfDay());
        QCOMPARE(holiday.title, QStringLiteral("(No title)"));
    }
};

QTEST_GUILESS_MAIN(GoogleParseTest)
#include "googleparsetest.moc"
