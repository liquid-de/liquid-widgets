// SPDX-License-Identifier: GPL-3.0-or-later
// org.liquidde.Calendar /Calendar: the calendar widget, the top bar and Liquid Settings all read
// events and the Google account state from here. Results are JSON strings, so every client can
// use them without D-Bus type plumbing.
#pragma once

#include "calendarevent.h"

#include <QDateTime>
#include <QObject>
#include <QTimer>

class GoogleClient;

class CalendarService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.liquidde.Calendar")
public:
    explicit CalendarService(QObject *parent = nullptr);
    void start();

    // {"configured", "clientId", "ownClient", "linked", "linking", "email", "syncing", "lastSync", "error"}
    Q_SCRIPTABLE QString Status() const;
    // Opens Google's sign-in page in the browser.
    Q_SCRIPTABLE void Link();
    Q_SCRIPTABLE void Unlink();
    // [{"id", "name", "color", "enabled"}]
    Q_SCRIPTABLE QString Calendars() const;
    Q_SCRIPTABLE void SetCalendarEnabled(const QString &id, bool enabled);
    // Events of the enabled calendars overlapping [from, to) (ISO 8601; empty = no limit).
    Q_SCRIPTABLE QString Events(const QString &from, const QString &to) const;
    Q_SCRIPTABLE void Refresh();
    // Uses this Google OAuth client ("Desktop app" type) from now on, saved in liquidcalendarrc.
    // Empty strings go back to the one built in, if any. A linked account is unlinked, since its
    // login belongs to the old client. Returns an error message, or "" when it worked.
    Q_SCRIPTABLE QString SetClient(const QString &clientId, const QString &clientSecret);

Q_SIGNALS:
    // "status", "calendars" or "events".
    Q_SCRIPTABLE void Changed(const QString &what);

private Q_SLOTS:
    void prepareForSleep(bool sleeping);

private:
    void sync();
    void finishSync(const QString &error);
    void setError(const QString &error);
    void loadCache();
    void saveCache() const;
    void clearAccount();
    bool calendarEnabled(const CalendarInfo &c) const;
    void loadFake(const QString &path);

    GoogleClient *m_google = nullptr;
    QString m_email;
    QString m_error;
    QList<CalendarInfo> m_calendars;
    QList<CalendarEvent> m_events;
    QDateTime m_lastSync;
    bool m_syncing = false;
    bool m_fake = false;
    bool m_fakeLinked = true;
    QString m_fakePath;
    QTimer m_timer;
};
