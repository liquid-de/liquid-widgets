// SPDX-License-Identifier: GPL-3.0-or-later
// Google Calendar over its REST API: signing in (OAuth 2 in the browser, with PKCE and a
// loopback redirect), keeping the refresh token in KWallet, and fetching calendars and events.
#pragma once

#include "calendarevent.h"

#include <QDateTime>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>

#include <functional>

class QOAuth2AuthorizationCodeFlow;
class QOAuthHttpServerReplyHandler;

class GoogleClient : public QObject
{
    Q_OBJECT
public:
    GoogleClient(const QString &clientId, const QString &clientSecret, QObject *parent = nullptr);

    bool isConfigured() const { return !m_clientId.isEmpty() && !m_clientSecret.isEmpty(); }
    QString clientId() const { return m_clientId; }
    // Switches to another OAuth client. Logins belong to a client, so unlink() first.
    void setClient(const QString &clientId, const QString &clientSecret);
    bool isLinked() const { return !m_refreshToken.isEmpty(); }
    bool isLinking() const { return m_flow != nullptr; }

    // Reads the refresh token from KWallet; emits tokenLoaded() either way.
    void loadToken();
    // Opens Google's sign-in page in the browser. Emits linked(email) or failed(message).
    void link();
    void cancelLink();
    // Revokes the token at Google and forgets it.
    void unlink();

    void fetchCalendars(std::function<void(const QList<CalendarInfo> &, const QString &error)> done);
    void fetchEvents(const CalendarInfo &calendar, const QDateTime &from, const QDateTime &to,
                     std::function<void(const QList<CalendarEvent> &, const QString &error)> done);

Q_SIGNALS:
    void tokenLoaded();
    void linkingChanged();
    void linked(const QString &email);
    void failed(const QString &message);
    // The stored login stopped working (revoked, or expired in Google's testing mode).
    void loginExpired();

private:
    using JsonDone = std::function<void(const QJsonObject &, const QString &error)>;
    void withToken(std::function<void(const QString &token, const QString &error)> fn);
    void refreshAccessToken();
    void getJson(const QUrl &url, JsonDone done);
    void getPages(const QUrl &url, QList<QJsonObject> pages, std::function<void(const QList<QJsonObject> &, const QString &)> done);
    void storeToken(const QString &refreshToken);
    void finishLink(const QString &accessToken, const QString &refreshToken, const QDateTime &expires);
    void endFlow();

    QString m_clientId;
    QString m_clientSecret;
    QString m_refreshToken;
    QString m_accessToken;
    QDateTime m_accessExpires;
    bool m_refreshing = false;
    QList<std::function<void(const QString &, const QString &)>> m_waiting;
    QNetworkAccessManager m_nam;
    QPointer<QOAuth2AuthorizationCodeFlow> m_flow;
    QPointer<QOAuthHttpServerReplyHandler> m_handler;
};
