// SPDX-License-Identifier: GPL-3.0-or-later
#include "calendarservice.h"
#include "googleclient.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

#include <memory>

namespace
{
constexpr int SyncMinutes = 5;

KSharedConfig::Ptr config()
{
    return KSharedConfig::openConfig(QStringLiteral("liquidcalendarrc"), KConfig::NoGlobals);
}

QString cachePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/liquid-calendar/events.json");
}

QString setting(const char *key, const char *builtIn)
{
    const QString value = config()->group(QStringLiteral("Google")).readEntry(key, QString());
    return value.isEmpty() ? QString::fromUtf8(builtIn) : value;
}

QString toJsonText(const QJsonArray &array)
{
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

// Fake data for testing: "+0d 13:30" is today at 13:30, "+2d" is the day after tomorrow.
QDateTime fakeTime(const QString &text, bool *allDay)
{
    const QStringList parts = text.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty() || (!parts.first().startsWith(QLatin1Char('+')) && !parts.first().startsWith(QLatin1Char('-'))))
        return {};
    const QDate day = QDate::currentDate().addDays(parts.first().chopped(1).toInt());
    *allDay = parts.size() < 2;
    return *allDay ? day.startOfDay() : QDateTime(day, QTime::fromString(parts.at(1), QStringLiteral("H:mm")));
}
}

CalendarService::CalendarService(QObject *parent)
    : QObject(parent)
{
    m_google = new GoogleClient(setting("ClientId", LIQUID_GOOGLE_CLIENT_ID), setting("ClientSecret", LIQUID_GOOGLE_CLIENT_SECRET), this);
    connect(m_google, &GoogleClient::linkingChanged, this, [this] {
        Q_EMIT Changed(QStringLiteral("status"));
    });
    connect(m_google, &GoogleClient::linked, this, [this](const QString &email) {
        m_email = email;
        KConfigGroup g = config()->group(QStringLiteral("Google"));
        g.writeEntry("Email", email);
        g.sync();
        setError({});
        sync();
    });
    connect(m_google, &GoogleClient::failed, this, &CalendarService::setError);
    connect(m_google, &GoogleClient::loginExpired, this, [this] {
        clearAccount();
    });
    m_timer.setInterval(SyncMinutes * 60 * 1000);
    connect(&m_timer, &QTimer::timeout, this, &CalendarService::sync);

    QDBusConnection::systemBus().connect(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
                                         QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("PrepareForSleep"), this,
                                         SLOT(prepareForSleep(bool)));
}

void CalendarService::start()
{
    const QString fake = qEnvironmentVariable("LIQUID_CALENDAR_FAKE");
    if (!fake.isEmpty()) {
        loadFake(fake);
        return;
    }
    loadCache();
    m_email = config()->group(QStringLiteral("Google")).readEntry("Email", QString());
    connect(m_google, &GoogleClient::tokenLoaded, this, [this] {
        if (!m_google->isLinked() && !m_events.isEmpty())
            clearAccount(); // the login is gone (KWallet reset): don't show stale events
        Q_EMIT Changed(QStringLiteral("status"));
        sync();
    });
    m_google->loadToken();
    m_timer.start();
}

void CalendarService::loadFake(const QString &path)
{
    m_fake = true;
    m_fakePath = path;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(i18n("Couldn't read %1", path));
        return;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    m_email = root.value(QLatin1String("email")).toString(QStringLiteral("you@example.com"));
    m_calendars.clear();
    for (const QJsonValue &v : root.value(QLatin1String("calendars")).toArray())
        m_calendars.append(CalendarInfo::fromJson(v.toObject()));
    m_events.clear();
    int n = 0;
    for (const QJsonValue &v : root.value(QLatin1String("events")).toArray()) {
        const QJsonObject o = v.toObject();
        CalendarEvent e;
        e.id = QStringLiteral("fake-%1").arg(++n);
        e.calendarId = o.value(QLatin1String("calendarId")).toString();
        e.title = o.value(QLatin1String("title")).toString();
        e.color = o.value(QLatin1String("color")).toString();
        e.link = o.value(QLatin1String("link")).toString(QStringLiteral("https://calendar.google.com/"));
        bool endAllDay = false;
        e.start = fakeTime(o.value(QLatin1String("start")).toString(), &e.allDay);
        e.end = fakeTime(o.value(QLatin1String("end")).toString(), &endAllDay);
        if (!e.start.isValid())
            continue;
        if (!e.end.isValid() || e.end < e.start)
            e.end = e.allDay ? e.start.addDays(1) : e.start;
        if (e.color.isEmpty()) {
            for (const CalendarInfo &c : std::as_const(m_calendars))
                if (c.id == e.calendarId)
                    e.color = c.color;
        }
        m_events.append(e);
    }
    m_lastSync = QDateTime::currentDateTime();
    Q_EMIT Changed(QStringLiteral("status"));
    Q_EMIT Changed(QStringLiteral("calendars"));
    Q_EMIT Changed(QStringLiteral("events"));
}

QString CalendarService::Status() const
{
    const bool linked = m_fake ? m_fakeLinked : m_google->isLinked();
    QJsonObject o{
        {QStringLiteral("configured"), m_fake || m_google->isConfigured()},
        {QStringLiteral("clientId"), m_google->clientId()},
        {QStringLiteral("ownClient"), !config()->group(QStringLiteral("Google")).readEntry("ClientId", QString()).isEmpty()},
        {QStringLiteral("linked"), linked},
        {QStringLiteral("linking"), !m_fake && m_google->isLinking()},
        {QStringLiteral("email"), linked ? m_email : QString()},
        {QStringLiteral("syncing"), m_syncing},
        {QStringLiteral("lastSync"), m_lastSync.isValid() ? m_lastSync.toString(Qt::ISODate) : QString()},
        {QStringLiteral("error"), m_error},
    };
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void CalendarService::Link()
{
    if (m_fake) {
        m_fakeLinked = true;
        loadFake(m_fakePath);
        return;
    }
    setError({});
    m_google->link();
}

void CalendarService::Unlink()
{
    if (m_fake) {
        m_fakeLinked = false;
        m_events.clear();
        m_calendars.clear();
        Q_EMIT Changed(QStringLiteral("status"));
        Q_EMIT Changed(QStringLiteral("calendars"));
        Q_EMIT Changed(QStringLiteral("events"));
        return;
    }
    m_google->unlink();
    clearAccount();
    setError({});
}

QString CalendarService::SetClient(const QString &clientId, const QString &clientSecret)
{
    const QString id = clientId.trimmed();
    const QString secret = clientSecret.trimmed();
    if (id.isEmpty() != secret.isEmpty())
        return i18n("Enter both the client ID and the client secret.");
    if (!id.isEmpty() && !id.endsWith(QLatin1String(".apps.googleusercontent.com")))
        return i18n("That isn't a Google client ID. It ends in .apps.googleusercontent.com.");
    if (m_fake)
        return {};

    KSharedConfig::Ptr cfg = config();
    KConfigGroup g = cfg->group(QStringLiteral("Google"));
    if (id == g.readEntry("ClientId", QString()) && secret == g.readEntry("ClientSecret", QString()))
        return {};
    if (m_google->isLinked()) {
        m_google->unlink(); // revokes with the old client, before switching
        clearAccount();
    }
    if (id.isEmpty()) {
        g.deleteEntry("ClientId");
        g.deleteEntry("ClientSecret");
    } else {
        g.writeEntry("ClientId", id);
        g.writeEntry("ClientSecret", secret);
    }
    cfg->sync();
    QFile::setPermissions(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/liquidcalendarrc"),
                          QFile::ReadOwner | QFile::WriteOwner);
    m_google->setClient(setting("ClientId", LIQUID_GOOGLE_CLIENT_ID), setting("ClientSecret", LIQUID_GOOGLE_CLIENT_SECRET));
    setError({});
    Q_EMIT Changed(QStringLiteral("status"));
    return {};
}

void CalendarService::clearAccount()
{
    m_email.clear();
    m_calendars.clear();
    m_events.clear();
    m_lastSync = {};
    KSharedConfig::Ptr cfg = config();
    cfg->group(QStringLiteral("Google")).deleteEntry("Email");
    cfg->deleteGroup(QStringLiteral("Calendars"));
    cfg->sync();
    QFile::remove(cachePath());
    Q_EMIT Changed(QStringLiteral("status"));
    Q_EMIT Changed(QStringLiteral("calendars"));
    Q_EMIT Changed(QStringLiteral("events"));
}

bool CalendarService::calendarEnabled(const CalendarInfo &c) const
{
    return config()->group(QStringLiteral("Calendars")).readEntry(c.id, c.enabled);
}

QString CalendarService::Calendars() const
{
    QJsonArray array;
    for (CalendarInfo c : m_calendars) {
        c.enabled = calendarEnabled(c);
        array.append(c.toJson());
    }
    return toJsonText(array);
}

void CalendarService::SetCalendarEnabled(const QString &id, bool enabled)
{
    KConfigGroup g = config()->group(QStringLiteral("Calendars"));
    g.writeEntry(id, enabled);
    g.sync();
    Q_EMIT Changed(QStringLiteral("calendars"));
    Q_EMIT Changed(QStringLiteral("events"));
    if (enabled && !m_fake)
        sync(); // its events weren't fetched while it was off
}

QString CalendarService::Events(const QString &from, const QString &to) const
{
    const QDateTime start = from.isEmpty() ? QDateTime() : QDateTime::fromString(from, Qt::ISODate);
    const QDateTime end = to.isEmpty() ? QDateTime() : QDateTime::fromString(to, Qt::ISODate);
    QSet<QString> enabled;
    for (const CalendarInfo &c : m_calendars)
        if (calendarEnabled(c))
            enabled.insert(c.id);
    QJsonArray array;
    for (const CalendarEvent &e : m_events) {
        if (!enabled.contains(e.calendarId))
            continue;
        if (start.isValid() && e.end <= start)
            continue;
        if (end.isValid() && e.start >= end)
            continue;
        array.append(e.toJson());
    }
    return toJsonText(array);
}

void CalendarService::Refresh()
{
    if (m_fake) {
        if (m_fakeLinked)
            loadFake(m_fakePath);
        return;
    }
    sync();
}

void CalendarService::prepareForSleep(bool sleeping)
{
    if (!sleeping) // just woke up: the network needs a moment
        QTimer::singleShot(10 * 1000, this, &CalendarService::Refresh);
}

void CalendarService::sync()
{
    if (m_fake || m_syncing || !m_google->isLinked())
        return;
    m_syncing = true;
    Q_EMIT Changed(QStringLiteral("status"));
    m_google->fetchCalendars([this](const QList<CalendarInfo> &calendars, const QString &error) {
        if (!error.isEmpty()) {
            finishSync(error);
            return;
        }
        m_calendars = calendars;
        Q_EMIT Changed(QStringLiteral("calendars"));

        const QDateTime from = QDate::currentDate().addDays(-31).startOfDay();
        const QDateTime to = QDate::currentDate().addDays(92).startOfDay();
        QList<CalendarInfo> wanted;
        for (const CalendarInfo &c : calendars)
            if (calendarEnabled(c))
                wanted.append(c);
        if (wanted.isEmpty()) {
            m_events.clear();
            finishSync({});
            return;
        }
        struct Pending {
            int left;
            QList<CalendarEvent> events;
            QString error;
        };
        auto pending = std::make_shared<Pending>(Pending{int(wanted.size()), {}, {}});
        for (const CalendarInfo &c : std::as_const(wanted)) {
            m_google->fetchEvents(c, from, to, [this, pending](const QList<CalendarEvent> &events, const QString &error) {
                pending->events += events;
                if (!error.isEmpty())
                    pending->error = error;
                if (--pending->left > 0)
                    return;
                if (pending->error.isEmpty())
                    m_events = pending->events; // on errors keep what we had
                finishSync(pending->error);
            });
        }
    });
}

void CalendarService::finishSync(const QString &error)
{
    m_syncing = false;
    if (error.isEmpty()) {
        m_lastSync = QDateTime::currentDateTime();
        saveCache();
    }
    m_error = error;
    Q_EMIT Changed(QStringLiteral("status"));
    Q_EMIT Changed(QStringLiteral("events"));
}

void CalendarService::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    Q_EMIT Changed(QStringLiteral("status"));
}

void CalendarService::loadCache()
{
    QFile file(cachePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    m_calendars.clear();
    for (const QJsonValue &v : root.value(QLatin1String("calendars")).toArray())
        m_calendars.append(CalendarInfo::fromJson(v.toObject()));
    m_events = eventsFromJson(root.value(QLatin1String("events")).toArray());
    m_lastSync = QDateTime::fromString(root.value(QLatin1String("lastSync")).toString(), Qt::ISODate);
}

void CalendarService::saveCache() const
{
    QDir().mkpath(QFileInfo(cachePath()).absolutePath());
    QSaveFile file(cachePath());
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner); // event titles are private
    QJsonArray calendars;
    for (const CalendarInfo &c : m_calendars)
        calendars.append(c.toJson());
    const QJsonObject root{
        {QStringLiteral("calendars"), calendars},
        {QStringLiteral("events"), eventsToJson(m_events)},
        {QStringLiteral("lastSync"), m_lastSync.toString(Qt::ISODate)},
    };
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    file.commit();
}
