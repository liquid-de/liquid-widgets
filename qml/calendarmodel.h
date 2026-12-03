// SPDX-License-Identifier: GPL-3.0-or-later
// CalendarModel: what the calendar widget and the top bar's clock popup show. Talks to
// liquid-calendard (org.liquidde.Calendar) and follows its Changed signal; without the daemon
// it simply reports "not linked" and no events.
#pragma once

#include "calendarevent.h"

#include <KConfigWatcher>

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration>

class CalendarModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool available READ available NOTIFY statusChanged)
    Q_PROPERTY(bool configured READ configured NOTIFY statusChanged)
    Q_PROPERTY(bool linked READ linked NOTIFY statusChanged)
    Q_PROPERTY(bool linking READ linking NOTIFY statusChanged)
    Q_PROPERTY(bool syncing READ syncing NOTIFY statusChanged)
    Q_PROPERTY(QString email READ email NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    // [{title, time, day, shortDay, showDay, color, link, allDay}]: today's remaining events, or the next
    // `upcomingCount` ones when today is free (then `upcoming` is true).
    Q_PROPERTY(QVariantList agenda READ agenda NOTIFY agendaChanged)
    Q_PROPERTY(bool upcoming READ upcoming NOTIFY agendaChanged)
    // Bumped whenever the events change, so bindings that call hasEvents() re-run.
    Q_PROPERTY(int revision READ revision NOTIFY agendaChanged)
    // Settings from liquidcalendarrc [Widget] (Liquid Settings → Widgets → Calendar).
    Q_PROPERTY(bool showLinkHint READ showLinkHint NOTIFY settingsChanged)
    Q_PROPERTY(int upcomingCount READ upcomingCount NOTIFY settingsChanged)

public:
    explicit CalendarModel(QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool configured() const { return m_configured; }
    bool linked() const { return m_linked; }
    bool linking() const { return m_linking; }
    bool syncing() const { return m_syncing; }
    QString email() const { return m_email; }
    QString error() const { return m_error; }
    QVariantList agenda() const { return m_agenda; }
    bool upcoming() const { return m_upcoming; }
    int revision() const { return m_revision; }
    bool showLinkHint() const { return m_showLinkHint; }
    int upcomingCount() const { return m_upcomingCount; }

    // Whether any event touches `day` (a JS Date; only its date counts).
    Q_INVOKABLE bool hasEvents(const QDateTime &day) const;
    Q_INVOKABLE void link();
    Q_INVOKABLE void refresh();
    // Opens Liquid Settings at a page, e.g. "internet-accounts" or "widgets/calendar".
    Q_INVOKABLE void openSettings(const QString &page = QStringLiteral("internet-accounts"));

Q_SIGNALS:
    void statusChanged();
    void agendaChanged();
    void settingsChanged();

private Q_SLOTS:
    void daemonChanged(const QString &what);

private:
    void fetchStatus();
    void fetchEvents();
    void rebuildAgenda();
    void readSettings();

    bool m_available = false;
    bool m_configured = false;
    bool m_linked = false;
    bool m_linking = false;
    bool m_syncing = false;
    QString m_email;
    QString m_error;
    QList<CalendarEvent> m_events;
    QSet<QDate> m_days;
    QVariantList m_agenda;
    bool m_upcoming = false;
    int m_revision = 0;
    bool m_showLinkHint = true;
    int m_upcomingCount = 3;
    QTimer m_tick;
    KConfigWatcher::Ptr m_watcher;
};
