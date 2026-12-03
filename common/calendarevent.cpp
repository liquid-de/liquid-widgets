// SPDX-License-Identifier: GPL-3.0-or-later
#include "calendarevent.h"

#include <KLocalizedString>

#include <QLocale>

#include <algorithm>

namespace
{
// Google Calendar's event colours (colorId 1–11), as its web UI shows them.
const char *const EventColors[] = {"#7986cb", "#33b679", "#8e24aa", "#e67c73", "#f6bf26", "#f4511e",
                                   "#039be5", "#616161", "#3f51b5", "#0b8043", "#d50000"};

QString dateTimeText(const QDateTime &dt, bool allDay)
{
    return allDay ? dt.date().toString(Qt::ISODate) : dt.toString(Qt::ISODateWithMs);
}

QDateTime parseDateTime(const QString &text, bool allDay)
{
    if (allDay)
        return QDate::fromString(text.left(10), Qt::ISODate).startOfDay();
    return QDateTime::fromString(text, Qt::ISODateWithMs).toLocalTime();
}

// Google's start/end object: {"date": "2026-12-03"} or {"dateTime": "2026-12-03T13:30:00+02:00"}.
QDateTime googleTime(const QJsonObject &o, bool *allDay)
{
    if (o.contains(QLatin1String("date"))) {
        *allDay = true;
        return QDate::fromString(o.value(QLatin1String("date")).toString(), Qt::ISODate).startOfDay();
    }
    *allDay = false;
    return QDateTime::fromString(o.value(QLatin1String("dateTime")).toString(), Qt::ISODateWithMs).toLocalTime();
}

bool beforeInAgenda(const CalendarEvent &a, const CalendarEvent &b)
{
    if (a.allDay != b.allDay)
        return a.allDay;
    if (a.start != b.start)
        return a.start < b.start;
    return a.title.localeAwareCompare(b.title) < 0;
}
}

QJsonObject CalendarEvent::toJson() const
{
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("calendarId"), calendarId},
        {QStringLiteral("title"), title},
        {QStringLiteral("color"), color},
        {QStringLiteral("link"), link},
        {QStringLiteral("allDay"), allDay},
        {QStringLiteral("start"), dateTimeText(start, allDay)},
        {QStringLiteral("end"), dateTimeText(end, allDay)},
    };
}

CalendarEvent CalendarEvent::fromJson(const QJsonObject &o)
{
    CalendarEvent e;
    e.id = o.value(QLatin1String("id")).toString();
    e.calendarId = o.value(QLatin1String("calendarId")).toString();
    e.title = o.value(QLatin1String("title")).toString();
    e.color = o.value(QLatin1String("color")).toString();
    e.link = o.value(QLatin1String("link")).toString();
    e.allDay = o.value(QLatin1String("allDay")).toBool();
    e.start = parseDateTime(o.value(QLatin1String("start")).toString(), e.allDay);
    e.end = parseDateTime(o.value(QLatin1String("end")).toString(), e.allDay);
    if (!e.end.isValid() || e.end <= e.start)
        e.end = e.allDay ? e.start.addDays(1) : e.start;
    return e;
}

QJsonObject CalendarInfo::toJson() const
{
    return {
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("color"), color},
        {QStringLiteral("enabled"), enabled},
    };
}

CalendarInfo CalendarInfo::fromJson(const QJsonObject &o)
{
    return {o.value(QLatin1String("id")).toString(), o.value(QLatin1String("name")).toString(),
            o.value(QLatin1String("color")).toString(), o.value(QLatin1String("enabled")).toBool(true)};
}

QJsonArray eventsToJson(const QList<CalendarEvent> &events)
{
    QJsonArray array;
    for (const CalendarEvent &e : events)
        array.append(e.toJson());
    return array;
}

QList<CalendarEvent> eventsFromJson(const QJsonArray &array)
{
    QList<CalendarEvent> events;
    events.reserve(array.size());
    for (const QJsonValue &v : array) {
        CalendarEvent e = CalendarEvent::fromJson(v.toObject());
        if (e.start.isValid())
            events.append(e);
    }
    return events;
}

Agenda agendaFor(const QDateTime &now, QList<CalendarEvent> events, int upcomingCount)
{
    const QDateTime tomorrow = now.date().addDays(1).startOfDay();
    Agenda agenda;
    for (const CalendarEvent &e : std::as_const(events)) {
        if (e.start < tomorrow && e.end > now)
            agenda.events.append(e);
    }
    if (!agenda.events.isEmpty()) {
        std::sort(agenda.events.begin(), agenda.events.end(), beforeInAgenda);
        return agenda;
    }

    agenda.upcoming = true;
    std::sort(events.begin(), events.end(), [](const CalendarEvent &a, const CalendarEvent &b) {
        return a.start != b.start ? a.start < b.start : beforeInAgenda(a, b);
    });
    for (const CalendarEvent &e : std::as_const(events)) {
        if (agenda.events.size() >= upcomingCount)
            break;
        if (e.start >= tomorrow)
            agenda.events.append(e);
    }
    return agenda;
}

QString dayLabel(QDate day, QDate today, QLocale::FormatType format)
{
    const qint64 days = today.daysTo(day);
    const QLocale locale;
    if (days == 0)
        return i18n("Today");
    if (days == 1)
        return i18n("Tomorrow");
    if (days > 1 && days < 7)
        return locale.dayName(day.dayOfWeek(), format);
    return locale.toString(day, QStringLiteral("ddd d MMM"));
}

QString timeLabel(const CalendarEvent &e)
{
    if (e.allDay)
        return i18n("All day");
    const QLocale locale;
    const QString from = locale.toString(e.start.time(), QLocale::ShortFormat);
    if (e.end <= e.start)
        return from;
    return from + QChar(0x2013) + locale.toString(e.end.time(), QLocale::ShortFormat);
}

QList<CalendarEvent> parseGoogleEvents(const QJsonObject &page, const QString &calendarId, const QString &calendarColor)
{
    QList<CalendarEvent> events;
    const QJsonArray items = page.value(QLatin1String("items")).toArray();
    for (const QJsonValue &v : items) {
        const QJsonObject item = v.toObject();
        if (item.value(QLatin1String("status")).toString() == QLatin1String("cancelled"))
            continue;
        bool declined = false;
        const QJsonArray attendees = item.value(QLatin1String("attendees")).toArray();
        for (const QJsonValue &a : attendees) {
            const QJsonObject attendee = a.toObject();
            if (attendee.value(QLatin1String("self")).toBool()
                && attendee.value(QLatin1String("responseStatus")).toString() == QLatin1String("declined"))
                declined = true;
        }
        if (declined)
            continue;

        CalendarEvent e;
        e.id = item.value(QLatin1String("id")).toString();
        e.calendarId = calendarId;
        e.title = item.value(QLatin1String("summary")).toString();
        if (e.title.isEmpty())
            e.title = i18n("(No title)");
        e.link = item.value(QLatin1String("htmlLink")).toString();
        bool endAllDay = false;
        e.start = googleTime(item.value(QLatin1String("start")).toObject(), &e.allDay);
        e.end = googleTime(item.value(QLatin1String("end")).toObject(), &endAllDay);
        if (!e.start.isValid())
            continue;
        if (!e.end.isValid() || e.end < e.start)
            e.end = e.allDay ? e.start.addDays(1) : e.start;
        const int colorId = item.value(QLatin1String("colorId")).toString().toInt();
        e.color = colorId >= 1 && colorId <= 11 ? QString::fromLatin1(EventColors[colorId - 1]) : calendarColor;
        events.append(e);
    }
    return events;
}
