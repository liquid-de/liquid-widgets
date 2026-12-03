// SPDX-License-Identifier: GPL-3.0-or-later
// Liquid Settings → Internet Accounts: link or unlink the Google account the calendar widget and
// the top bar's calendar use, and pick which of its calendars to show. Everything goes through
// liquid-calendard (org.liquidde.Calendar /Calendar), which keeps the login in KWallet.

#include <controls.h>
#include <page.h>

#include <KLocalizedString>
#include <KPluginFactory>

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QStandardPaths>

namespace
{
const QString Service = QStringLiteral("org.liquidde.Calendar");
const QString Path = QStringLiteral("/Calendar");
const QColor Tint(0, 122, 255);
const QColor GoogleTint(66, 133, 244);

QDBusMessage daemonCall(const QString &method, const QVariantList &args = {})
{
    auto msg = QDBusMessage::createMethodCall(Service, Path, Service, method);
    msg.setArguments(args);
    // Opening the page may start the daemon (that writes nothing), except in autotests.
    msg.setAutoStartService(!QStandardPaths::isTestModeEnabled());
    return msg;
}

QWidget *colorDot(const QString &color)
{
    auto *dot = new QLabel;
    dot->setFixedSize(12, 12);
    dot->setStyleSheet(QStringLiteral("background: %1; border-radius: 6px;").arg(color.isEmpty() ? QStringLiteral("#8e8e93") : color));
    return dot;
}
}

class AccountsPage : public SettingsPage
{
    Q_OBJECT
public:
    AccountsPage(QObject *parent, const KPluginMetaData &, const QVariantList &)
        : SettingsPage(qobject_cast<QWidget *>(parent))
    {
        addHero(QStringLiteral("applications-internet"), Tint, i18n("Internet Accounts"),
                i18n("Accounts for the calendar widget and the top bar's calendar. LiquidDE only reads your calendars; it never changes them."));
        m_google = addCard(i18n("Google"));
        m_status = addFootnote(QString());
        m_status->hide();
        // Heading, card and footnote separately, so all three hide while nothing is linked.
        m_calendarsHeading = addHeading(i18n("Calendars"));
        m_calendars = addCard();
        m_calendarsNote = addFootnote(i18n("Events from the calendars that are on show in the calendar widget and the top bar."));
        showCalendarsCard(false);
        buildClientCard();
        addStretch();

        auto bus = QDBusConnection::sessionBus();
        bus.connect(Service, Path, Service, QStringLiteral("Changed"), this, SLOT(daemonChanged(QString)));
        auto *watcher = new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
        connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &AccountsPage::refresh);
        refresh();
    }

    void activated() override { refresh(); }

private Q_SLOTS:
    void daemonChanged(const QString &) { refresh(); }

private:
    void refresh()
    {
        auto *status = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Status"))), this);
        connect(status, &QDBusPendingCallWatcher::finished, this, [this, status] {
            status->deleteLater();
            QDBusPendingReply<QString> reply = *status;
            showStatus(reply.isError(), QJsonDocument::fromJson(reply.value().toUtf8()).object());
        });
        auto *calendars = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Calendars"))), this);
        connect(calendars, &QDBusPendingCallWatcher::finished, this, [this, calendars] {
            calendars->deleteLater();
            QDBusPendingReply<QString> reply = *calendars;
            showCalendars(reply.isError() ? QString() : reply.value());
        });
    }

    void showStatus(bool missing, const QJsonObject &s)
    {
        const QString key = missing ? QStringLiteral("missing") : QString::fromUtf8(QJsonDocument(s).toJson(QJsonDocument::Compact));
        if (key == m_lastStatus)
            return;
        m_lastStatus = key;
        m_google->clear();

        const bool linked = s.value(QLatin1String("linked")).toBool();
        if (missing) {
            m_google->addRow(i18n("Google"), nullptr, i18n("The calendar service (liquid-calendard) isn't installed or didn't start."));
        } else if (!s.value(QLatin1String("configured")).toBool()) {
            Row *row = m_google->addRow(i18n("Google"), nullptr, i18n("Add a Google sign-in client below to link your account."));
            row->setLeading(new IconTile(QStringLiteral("internet-services"), GoogleTint));
        } else if (linked) {
            auto *unlink = Controls::button(i18n("Unlink"));
            connect(unlink, &QPushButton::clicked, this, [] {
                QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Unlink")));
            });
            const QString email = s.value(QLatin1String("email")).toString();
            Row *row = m_google->addRow(email.isEmpty() ? i18n("Google account") : email, unlink, i18n("Calendars"));
            row->setLeading(new IconTile(QStringLiteral("internet-services"), GoogleTint));
        } else if (s.value(QLatin1String("linking")).toBool()) {
            auto *waiting = Controls::button(i18n("Waiting…"));
            waiting->setEnabled(false);
            Row *row = m_google->addRow(i18n("Google"), waiting, i18n("Finish signing in in your web browser."));
            row->setLeading(new IconTile(QStringLiteral("internet-services"), GoogleTint));
        } else {
            auto *link = Controls::button(i18n("Link…"), nullptr, true);
            connect(link, &QPushButton::clicked, this, [] {
                QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("Link")));
            });
            Row *row = m_google->addRow(i18n("Google"), link, i18n("Show your Google Calendar events on the desktop and in the top bar"));
            row->setLeading(new IconTile(QStringLiteral("internet-services"), GoogleTint));
        }

        QString note = s.value(QLatin1String("error")).toString();
        const QDateTime last = QDateTime::fromString(s.value(QLatin1String("lastSync")).toString(), Qt::ISODate);
        if (note.isEmpty() && linked) {
            if (s.value(QLatin1String("syncing")).toBool())
                note = i18n("Syncing…");
            else if (last.isValid())
                note = i18n("Last synced %1.", QLocale().toString(last.toLocalTime().time(), QLocale::ShortFormat));
        }
        m_status->setText(note);
        m_status->setVisible(!note.isEmpty());
        m_linked = linked;
        showCalendarsCard(linked && !m_calendars->isEmpty());
        showClient(missing, s);
    }

    // "Google sign-in client": the OAuth client the service signs in with. LiquidDE doesn't ship
    // one yet, so people make their own in Google Cloud and paste it here.
    void buildClientCard()
    {
        m_clientHeading = addHeading(i18n("Google sign-in client"));
        m_client = addCard();
        m_clientNote = addFootnote(i18n("Make an OAuth client of the type “Desktop app” in the Google Cloud console, with the Google "
                                        "Calendar API turned on, and paste its ID and secret here. Changing the client unlinks your account."));
        m_clientId = Controls::field();
        m_clientId->setPlaceholderText(QStringLiteral("…apps.googleusercontent.com"));
        m_clientId->setMinimumWidth(300);
        m_client->addRow(i18n("Client ID"), m_clientId);
        m_clientSecret = Controls::field();
        m_clientSecret->setEchoMode(QLineEdit::Password);
        m_clientSecret->setPlaceholderText(QStringLiteral("GOCSPX-…"));
        m_clientSecret->setMinimumWidth(300);
        m_client->addRow(i18n("Client secret"), m_clientSecret);

        m_saveClient = Controls::button(i18n("Save"), nullptr, true);
        m_removeClient = Controls::button(i18n("Remove"));
        m_clientResult = m_client->addRow(QString(), Controls::hbox({m_removeClient, m_saveClient}));
        connect(m_saveClient, &QPushButton::clicked, this, [this] {
            setClient(m_clientId->text(), m_clientSecret->text());
        });
        connect(m_removeClient, &QPushButton::clicked, this, [this] {
            setClient({}, {});
        });
        connect(m_clientId, &QLineEdit::returnPressed, m_saveClient, &QPushButton::click);
        connect(m_clientSecret, &QLineEdit::returnPressed, m_saveClient, &QPushButton::click);
        showClientCard(false);
    }

    void showClientCard(bool on)
    {
        m_clientHeading->setVisible(on);
        m_client->setVisible(on);
        m_clientNote->setVisible(on);
    }

    void setClient(const QString &id, const QString &secret)
    {
        auto *call = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("SetClient"), {id, secret})), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
            call->deleteLater();
            QDBusPendingReply<QString> reply = *call;
            const QString error = reply.isError() ? reply.error().message() : reply.value();
            if (error.isEmpty()) {
                m_clientSecret->clear();
                m_clientResult->setText(i18n("Saved."));
            } else {
                m_clientResult->setText(error);
            }
        });
    }

    void showClient(bool missing, const QJsonObject &s)
    {
        showClientCard(!missing);
        const bool own = s.value(QLatin1String("ownClient")).toBool();
        const QString id = s.value(QLatin1String("clientId")).toString();
        if (!m_clientId->hasFocus() && id != m_shownClientId) {
            m_clientId->setText(own ? id : QString());
            m_clientId->setCursorPosition(0); // show the start of the ID, not its end
            m_shownClientId = id;
        }
        m_clientSecret->setPlaceholderText(own ? i18n("Saved") : QStringLiteral("GOCSPX-…"));
        m_removeClient->setVisible(own);
    }

    void showCalendars(const QString &json)
    {
        if (json == m_lastCalendars)
            return;
        m_lastCalendars = json;
        m_calendars->clear();
        const QJsonArray calendars = QJsonDocument::fromJson(json.toUtf8()).array();
        for (const QJsonValue &v : calendars) {
            const QJsonObject c = v.toObject();
            const QString id = c.value(QLatin1String("id")).toString();
            Switch *on = m_calendars->addSwitch(c.value(QLatin1String("name")).toString());
            on->setCheckedSilently(c.value(QLatin1String("enabled")).toBool());
            m_calendars->rows().constLast()->setLeading(colorDot(c.value(QLatin1String("color")).toString()));
            connect(on, &Switch::toggled, this, [id](bool enabled) {
                QDBusConnection::sessionBus().asyncCall(daemonCall(QStringLiteral("SetCalendarEnabled"), {id, enabled}));
            });
        }
        showCalendarsCard(m_linked && !m_calendars->isEmpty());
    }

    void showCalendarsCard(bool on)
    {
        m_calendarsHeading->setVisible(on);
        m_calendars->setVisible(on);
        m_calendarsNote->setVisible(on);
    }

    Card *m_google = nullptr;
    Card *m_calendars = nullptr;
    QLabel *m_calendarsHeading = nullptr;
    QLabel *m_calendarsNote = nullptr;
    Card *m_client = nullptr;
    QLabel *m_clientHeading = nullptr;
    QLabel *m_clientNote = nullptr;
    QLineEdit *m_clientId = nullptr;
    QLineEdit *m_clientSecret = nullptr;
    QPushButton *m_saveClient = nullptr;
    QPushButton *m_removeClient = nullptr;
    Row *m_clientResult = nullptr;
    QString m_shownClientId;
    QLabel *m_status = nullptr;
    QString m_lastStatus;
    QString m_lastCalendars;
    bool m_linked = false;
};

K_PLUGIN_CLASS_WITH_JSON(AccountsPage, "accounts.json")

#include "accounts.moc"
