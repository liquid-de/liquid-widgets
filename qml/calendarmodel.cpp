// SPDX-License-Identifier: GPL-3.0-or-later
#include "calendarmodel.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

namespace
{
const QString Service = QStringLiteral("org.liquidde.Calendar");
const QString Path = QStringLiteral("/Calendar");
const QString ConfigFile = QStringLiteral("liquidcalendarrc");

QDBusMessage daemonCall(const QString &method, const QVariantList &args = {})
{
    auto msg = QDBusMessage::createMethodCall(Service, Path, Service, method);
    msg.setArguments(args);
    return msg;
}
}

CalendarModel::CalendarModel(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(Service, Path, Service, QStringLiteral("Changed"), this, SLOT(daemonChanged(QString)));
    auto *watcher = new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &newOwner) {
        if (newOwner.isEmpty()) {
            m_available = false;
            Q_EMIT statusChanged();
        } else {
            fetchStatus();
            fetchEvents();
        }
    });

    // The agenda moves on by itself: events end, the day changes.
    m_tick.setInterval(60 * 1000);
    connect(&m_tick, &QTimer::timeout, this, &CalendarModel::rebuildAgenda);
    m_tick.start();

    m_watcher = KConfigWatcher::create(KSharedConfig::openConfig(ConfigFile, KConfig::NoGlobals));
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("Widget"))
            readSettings();
    });
    readSettings();

    // Calling the daemon starts it (D-Bus activation) if it isn't running yet.
    fetchStatus();
    fetchEvents();
}

void CalendarModel::readSettings()
{
    KSharedConfig::Ptr cfg = KSharedConfig::openConfig(ConfigFile, KConfig::NoGlobals);
    cfg->reparseConfiguration();
    const KConfigGroup g = cfg->group(QStringLiteral("Widget"));
    const bool hint = g.readEntry("ShowLinkHint", true);
    const int count = std::clamp(g.readEntry("UpcomingCount", 3), 1, 5);
    if (hint == m_showLinkHint && count == m_upcomingCount)
        return;
    const bool countChanged = count != m_upcomingCount;
    m_showLinkHint = hint;
    m_upcomingCount = count;
    Q_EMIT settingsChanged();
    if (countChanged)
        rebuildAgenda();
}

void CalendarModel::daemonChanged(const QString &what)
{
    if (what == QLatin1String("status"))
        fetchStatus();
    else if (what == QLatin1String("events"))
        fetchEvents();
}

void CalendarModel::fetchStatus()
{
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Status"))), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        QDBusPendingReply<QString> reply = *call;
        const bool available = !reply.isError();
        const QJsonObject o = QJsonDocument::fromJson(reply.value().toUtf8()).object();
        m_available = available;
        m_configured = o.value(QLatin1String("configured")).toBool();
        m_linked = o.value(QLatin1String("linked")).toBool();
        m_linking = o.value(QLatin1String("linking")).toBool();
        m_syncing = o.value(QLatin1String("syncing")).toBool();
        m_email = o.value(QLatin1String("email")).toString();
        m_error = o.value(QLatin1String("error")).toString();
        Q_EMIT statusChanged();
    });
}

void CalendarModel::fetchEvents()
{
    auto *call = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Events"), {QString(), QString()})), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        QDBusPendingReply<QString> reply = *call;
        m_events = reply.isError() ? QList<CalendarEvent>() : eventsFromJson(QJsonDocument::fromJson(reply.value().toUtf8()).array());
        m_days.clear();
        for (const CalendarEvent &e : std::as_const(m_events)) {
            // Up to a few months per event is plenty for dots in a month grid.
            const QDate last = e.end.addMSecs(-1).date();
            for (QDate d = e.start.date(); d <= last && m_days.size() < 4000; d = d.addDays(1))
                m_days.insert(d);
        }
        ++m_revision;
        rebuildAgenda();
    });
}

void CalendarModel::rebuildAgenda()
{
    const QDateTime now = QDateTime::currentDateTime();
    const Agenda agenda = agendaFor(now, m_events, m_upcomingCount);
    QVariantList items;
    QDate previous;
    for (const CalendarEvent &e : agenda.events) {
        const QDate day = agenda.upcoming ? e.start.date() : now.date();
        items.append(QVariantMap{
            {QStringLiteral("title"), e.title},
            {QStringLiteral("time"), timeLabel(e)},
            {QStringLiteral("day"), dayLabel(day, now.date())},
            // "ma" instead of "maanantaina", for where space is tight.
            {QStringLiteral("shortDay"), dayLabel(day, now.date(), QLocale::ShortFormat)},
            {QStringLiteral("showDay"), agenda.upcoming && day != previous},
            {QStringLiteral("color"), e.color.isEmpty() ? QStringLiteral("#039be5") : e.color},
            {QStringLiteral("link"), e.link},
            {QStringLiteral("allDay"), e.allDay},
        });
        previous = day;
    }
    if (items == m_agenda && agenda.upcoming == m_upcoming)
        return;
    m_agenda = items;
    m_upcoming = agenda.upcoming;
    Q_EMIT agendaChanged();
}

bool CalendarModel::hasEvents(const QDateTime &day) const
{
    return m_days.contains(day.date());
}

void CalendarModel::link()
{
    QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Link")));
}

void CalendarModel::refresh()
{
    QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Refresh")));
}

void CalendarModel::openSettings(const QString &page)
{
    QProcess::startDetached(QStringLiteral("liquid-settings"), {page});
}
