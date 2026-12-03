// SPDX-License-Identifier: GPL-3.0-or-later
// What the widget and the top bar list: today's remaining events, else the next few.
#include "calendarevent.h"

#include <QTest>

namespace
{
const QDate Today(2026, 12, 3);

CalendarEvent timed(const QString &title, int dayOffset, QTime from, QTime to, int endDayOffset = -1)
{
    CalendarEvent e;
    e.title = title;
    e.start = QDateTime(Today.addDays(dayOffset), from);
    e.end = QDateTime(Today.addDays(endDayOffset < 0 ? dayOffset : endDayOffset), to);
    return e;
}

CalendarEvent allDay(const QString &title, int dayOffset, int days = 1)
{
    CalendarEvent e;
    e.title = title;
    e.allDay = true;
    e.start = Today.addDays(dayOffset).startOfDay();
    e.end = Today.addDays(dayOffset + days).startOfDay();
    return e;
}

QStringList titles(const Agenda &a)
{
    QStringList out;
    for (const CalendarEvent &e : a.events)
        out << e.title;
    return out;
}
}

class AgendaTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void todaysEventsInOrder()
    {
        const QList<CalendarEvent> events{
            timed(QStringLiteral("Girls coding club"), 0, QTime(15, 30), QTime(16, 30)),
            timed(QStringLiteral("Bicycle tune-up"), 0, QTime(13, 30), QTime(14, 15)),
            allDay(QStringLiteral("Birthday"), 0),
            timed(QStringLiteral("Tomorrow thing"), 1, QTime(9, 0), QTime(10, 0)),
        };
        const Agenda a = agendaFor(QDateTime(Today, QTime(12, 0)), events, 3);
        QVERIFY(!a.upcoming);
        QCOMPARE(titles(a), (QStringList{QStringLiteral("Birthday"), QStringLiteral("Bicycle tune-up"), QStringLiteral("Girls coding club")}));
    }

    void endedEventsDrop()
    {
        const QList<CalendarEvent> events{
            timed(QStringLiteral("Morning"), 0, QTime(8, 0), QTime(9, 0)),
            timed(QStringLiteral("Evening"), 0, QTime(18, 0), QTime(19, 0)),
        };
        QCOMPARE(titles(agendaFor(QDateTime(Today, QTime(9, 0)), events, 3)), QStringList{QStringLiteral("Evening")});
        // An event that's on right now still counts.
        QCOMPARE(titles(agendaFor(QDateTime(Today, QTime(18, 30)), events, 3)), QStringList{QStringLiteral("Evening")});
    }

    void upcomingWhenTodayIsFree()
    {
        const QList<CalendarEvent> events{
            timed(QStringLiteral("Earlier today"), 0, QTime(8, 0), QTime(9, 0)),
            timed(QStringLiteral("D"), 5, QTime(9, 0), QTime(10, 0)),
            timed(QStringLiteral("B"), 1, QTime(15, 0), QTime(16, 0)),
            allDay(QStringLiteral("A"), 1),
            timed(QStringLiteral("C"), 2, QTime(9, 0), QTime(10, 0)),
            timed(QStringLiteral("Past"), -3, QTime(9, 0), QTime(10, 0)),
        };
        const Agenda a = agendaFor(QDateTime(Today, QTime(20, 0)), events, 3);
        QVERIFY(a.upcoming);
        QCOMPARE(titles(a), (QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}));
        QCOMPARE(agendaFor(QDateTime(Today, QTime(20, 0)), events, 1).events.size(), 1);
    }

    void nothingAtAll()
    {
        const Agenda a = agendaFor(QDateTime(Today, QTime(12, 0)), {}, 3);
        QVERIFY(a.upcoming);
        QVERIFY(a.events.isEmpty());
    }

    void acrossMidnightAndMultiDay()
    {
        const QList<CalendarEvent> events{
            timed(QStringLiteral("Night shift"), -1, QTime(22, 0), QTime(2, 0), 0),
            allDay(QStringLiteral("Trip"), -2, 4),
        };
        // 01:00: the night shift is still on and the trip covers today.
        QCOMPARE(titles(agendaFor(QDateTime(Today, QTime(1, 0)), events, 3)),
                 (QStringList{QStringLiteral("Trip"), QStringLiteral("Night shift")}));
        // A trip that ended yesterday (end is exclusive) is gone.
        QVERIFY(agendaFor(QDateTime(Today, QTime(12, 0)), {allDay(QStringLiteral("Over"), -2, 2)}, 3).events.isEmpty());
    }

    void labels()
    {
        QCOMPARE(dayLabel(Today, Today), QStringLiteral("Today"));
        QCOMPARE(dayLabel(Today.addDays(1), Today), QStringLiteral("Tomorrow"));
        QCOMPARE(dayLabel(Today.addDays(3), Today), QLocale().dayName(Today.addDays(3).dayOfWeek()));
        QCOMPARE(dayLabel(Today.addDays(3), Today, QLocale::ShortFormat), QLocale().dayName(Today.addDays(3).dayOfWeek(), QLocale::ShortFormat));
        QCOMPARE(timeLabel(allDay(QStringLiteral("x"), 0)), QStringLiteral("All day"));
        const CalendarEvent e = timed(QStringLiteral("x"), 0, QTime(13, 30), QTime(14, 15));
        QCOMPARE(timeLabel(e), QLocale().toString(QTime(13, 30), QLocale::ShortFormat) + QChar(0x2013)
                     + QLocale().toString(QTime(14, 15), QLocale::ShortFormat));
    }

    void jsonRoundTrip()
    {
        const QList<CalendarEvent> events{allDay(QStringLiteral("All"), 0, 2), timed(QStringLiteral("Timed"), 1, QTime(9, 5), QTime(9, 50))};
        const QList<CalendarEvent> back = eventsFromJson(eventsToJson(events));
        QCOMPARE(back.size(), 2);
        QCOMPARE(back[0].start, events[0].start);
        QCOMPARE(back[0].end, events[0].end);
        QVERIFY(back[0].allDay);
        QCOMPARE(back[1].start, events[1].start);
        QCOMPARE(back[1].end, events[1].end);
    }
};

QTEST_GUILESS_MAIN(AgendaTest)
#include "agendatest.moc"
