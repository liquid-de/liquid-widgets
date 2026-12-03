// SPDX-License-Identifier: GPL-3.0-or-later
// Calendar events as the daemon, the QML module and the tests see them, plus the rules for what
// the widget and the top bar list ("today, or the next few when today is free").
#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QLocale>
#include <QString>

struct CalendarEvent {
    QString id;
    QString calendarId;
    QString title;
    QString color; // "#rrggbb"
    QString link;  // opens the event in Google Calendar
    QDateTime start;
    QDateTime end; // exclusive; for all-day events the start of the day after the last day
    bool allDay = false;

    bool overlaps(const QDateTime &from, const QDateTime &to) const { return start < to && end > from; }
    bool coversDay(QDate day) const { return overlaps(day.startOfDay(), day.addDays(1).startOfDay()); }

    // JSON as cached and sent over D-Bus. All-day events use plain dates ("2026-12-03").
    QJsonObject toJson() const;
    static CalendarEvent fromJson(const QJsonObject &o);
};

struct CalendarInfo {
    QString id;
    QString name;
    QString color;
    bool enabled = true;

    QJsonObject toJson() const;
    static CalendarInfo fromJson(const QJsonObject &o);
};

QJsonArray eventsToJson(const QList<CalendarEvent> &events);
QList<CalendarEvent> eventsFromJson(const QJsonArray &array);

struct Agenda {
    QList<CalendarEvent> events;
    bool upcoming = false; // true: today has nothing left, these are the next events
};

// Today's events that haven't ended yet (all-day first, then by start time). When there are
// none, the next `upcomingCount` events starting after today.
Agenda agendaFor(const QDateTime &now, QList<CalendarEvent> events, int upcomingCount);

// "Today", "Tomorrow", "Friday" (within a week) or "Fri 12 Dec".
QString dayLabel(QDate day, QDate today, QLocale::FormatType format = QLocale::LongFormat);
// "All day", or "13:30–14:15" / "1:30–2:15 PM" in the user's locale.
QString timeLabel(const CalendarEvent &e);

// Parses one page of Google's events.list response for a calendar. `calendarColor` is used
// for events without a colour of their own. Cancelled events and ones you declined are left out.
QList<CalendarEvent> parseGoogleEvents(const QJsonObject &page, const QString &calendarId, const QString &calendarColor);
