// SPDX-License-Identifier: GPL-3.0-or-later
#include "googleclient.h"

#include <KLocalizedString>

#include <QProcess>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QOAuth2AuthorizationCodeFlow>
#include <QOAuthHttpServerReplyHandler>
#include <QUrlQuery>

#include <qt6keychain/keychain.h>

namespace
{
const QString KeychainService = QStringLiteral("LiquidDE Calendar");
const QString KeychainKey = QStringLiteral("google-refresh-token");
const QUrl AuthUrl(QStringLiteral("https://accounts.google.com/o/oauth2/v2/auth"));
const QUrl TokenUrl(QStringLiteral("https://oauth2.googleapis.com/token"));
const QUrl RevokeUrl(QStringLiteral("https://oauth2.googleapis.com/revoke"));
const QUrl UserInfoUrl(QStringLiteral("https://openidconnect.googleapis.com/v1/userinfo"));
const QString Api = QStringLiteral("https://www.googleapis.com/calendar/v3");
const QString CalendarScope = QStringLiteral("https://www.googleapis.com/auth/calendar.readonly");

QString networkError(QNetworkReply *reply, const QJsonObject &body)
{
    const QJsonValue err = body.value(QLatin1String("error"));
    QString detail = err.isObject() ? err.toObject().value(QLatin1String("message")).toString() : err.toString();
    if (detail.isEmpty())
        detail = body.value(QLatin1String("error_description")).toString();
    if (detail.isEmpty())
        detail = reply->errorString();
    return i18n("Google Calendar: %1", detail);
}
}

GoogleClient::GoogleClient(const QString &clientId, const QString &clientSecret, QObject *parent)
    : QObject(parent)
    , m_clientId(clientId)
    , m_clientSecret(clientSecret)
{
}

void GoogleClient::loadToken()
{
    auto *job = new QKeychain::ReadPasswordJob(KeychainService, this);
    job->setKey(KeychainKey);
    job->setAutoDelete(true);
    connect(job, &QKeychain::Job::finished, this, [this, job] {
        if (job->error() == QKeychain::NoError)
            m_refreshToken = job->textData();
        Q_EMIT tokenLoaded();
    });
    job->start();
}

void GoogleClient::storeToken(const QString &refreshToken)
{
    if (refreshToken.isEmpty()) {
        auto *job = new QKeychain::DeletePasswordJob(KeychainService, this);
        job->setKey(KeychainKey);
        job->setAutoDelete(true);
        job->start();
        return;
    }
    auto *job = new QKeychain::WritePasswordJob(KeychainService, this);
    job->setKey(KeychainKey);
    job->setTextData(refreshToken);
    job->setAutoDelete(true);
    connect(job, &QKeychain::Job::finished, this, [this, job] {
        if (job->error() != QKeychain::NoError)
            Q_EMIT failed(i18n("Couldn't save the Google login in KWallet: %1", job->errorString()));
    });
    job->start();
}

void GoogleClient::link()
{
    if (!isConfigured()) {
        Q_EMIT failed(i18n("Google sign-in isn't set up in this build."));
        return;
    }
    endFlow();

    if (!isConfigured()) {
        Q_EMIT failed(i18n("Add a Google sign-in client first."));
        return;
    }
    m_handler = new QOAuthHttpServerReplyHandler(QHostAddress::LocalHost, 0, this);
    if (!m_handler->isListening()) {
        delete m_handler;
        Q_EMIT failed(i18n("Couldn't start the sign-in helper on this computer."));
        return;
    }
    m_flow = new QOAuth2AuthorizationCodeFlow(this);
    m_flow->setAuthorizationUrl(AuthUrl);
    m_flow->setTokenUrl(TokenUrl);
    m_flow->setClientIdentifier(m_clientId);
    m_flow->setClientIdentifierSharedKey(m_clientSecret);
    m_flow->setRequestedScopeTokens({QByteArrayLiteral("openid"), QByteArrayLiteral("email"), CalendarScope.toUtf8()});
    m_flow->setPkceMethod(QOAuth2AuthorizationCodeFlow::PkceMethod::S256);
    m_flow->setReplyHandler(m_handler);
    // Ask for a refresh token, and show the consent screen so Google sends one again on relink.
    m_flow->setModifyParametersFunction([](QAbstractOAuth::Stage stage, QMultiMap<QString, QVariant> *params) {
        if (stage == QAbstractOAuth::Stage::RequestingAuthorization) {
            params->replace(QStringLiteral("access_type"), QStringLiteral("offline"));
            params->replace(QStringLiteral("prompt"), QStringLiteral("consent"));
        }
    });
    // The daemon has no GUI connection of its own, so the desktop's opener starts the browser.
    connect(m_flow, &QAbstractOAuth::authorizeWithBrowser, this, [this](const QUrl &url) {
        if (!QProcess::startDetached(QStringLiteral("xdg-open"), {url.toString(QUrl::FullyEncoded)}))
            Q_EMIT failed(i18n("Couldn't open your web browser for the Google sign-in."));
    });
    connect(m_flow, &QAbstractOAuth::granted, this, [this] {
        finishLink(m_flow->token(), m_flow->refreshToken(), m_flow->expirationAt());
    });
    connect(m_flow, &QAbstractOAuth2::serverReportedErrorOccurred, this, [this](const QString &error, const QString &description) {
        endFlow();
        Q_EMIT failed(error == QLatin1String("access_denied") ? i18n("Sign-in was cancelled.")
                                                              : i18n("Google sign-in failed: %1", description.isEmpty() ? error : description));
    });
    connect(m_flow, &QAbstractOAuth::requestFailed, this, [this](QAbstractOAuth::Error) {
        endFlow();
        Q_EMIT failed(i18n("Google sign-in failed. Check your connection and try again."));
    });
    m_flow->grant();
    Q_EMIT linkingChanged();
}

void GoogleClient::cancelLink()
{
    if (m_flow) {
        endFlow();
        Q_EMIT linkingChanged();
    }
}

void GoogleClient::endFlow()
{
    if (m_flow)
        m_flow->deleteLater();
    if (m_handler) {
        m_handler->close();
        m_handler->deleteLater();
    }
    m_flow.clear();
    m_handler.clear();
}

void GoogleClient::finishLink(const QString &accessToken, const QString &refreshToken, const QDateTime &expires)
{
    endFlow();
    Q_EMIT linkingChanged();
    if (refreshToken.isEmpty()) {
        Q_EMIT failed(i18n("Google didn't hand out a lasting login. Unlink LiquidDE in your Google account's security settings and try again."));
        return;
    }
    m_refreshToken = refreshToken;
    m_accessToken = accessToken;
    m_accessExpires = expires.isValid() ? expires : QDateTime::currentDateTimeUtc().addSecs(3000);
    storeToken(refreshToken);
    getJson(UserInfoUrl, [this](const QJsonObject &info, const QString &) {
        Q_EMIT linked(info.value(QLatin1String("email")).toString());
    });
}

void GoogleClient::unlink()
{
    cancelLink();
    if (!m_refreshToken.isEmpty()) {
        QNetworkRequest request(RevokeUrl);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
        QUrlQuery body;
        body.addQueryItem(QStringLiteral("token"), m_refreshToken);
        QNetworkReply *reply = m_nam.post(request, body.toString(QUrl::FullyEncoded).toUtf8());
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    }
    m_refreshToken.clear();
    m_accessToken.clear();
    m_accessExpires = {};
    storeToken({});
}

void GoogleClient::withToken(std::function<void(const QString &, const QString &)> fn)
{
    if (!isLinked()) {
        fn({}, i18n("No Google account is linked."));
        return;
    }
    if (!m_accessToken.isEmpty() && m_accessExpires > QDateTime::currentDateTimeUtc().addSecs(60)) {
        fn(m_accessToken, {});
        return;
    }
    m_waiting.append(std::move(fn));
    refreshAccessToken();
}

void GoogleClient::refreshAccessToken()
{
    if (m_refreshing)
        return;
    m_refreshing = true;
    QNetworkRequest request(TokenUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QUrlQuery body;
    body.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("refresh_token"));
    body.addQueryItem(QStringLiteral("refresh_token"), m_refreshToken);
    body.addQueryItem(QStringLiteral("client_id"), m_clientId);
    if (!m_clientSecret.isEmpty())
        body.addQueryItem(QStringLiteral("client_secret"), m_clientSecret);
    QNetworkReply *reply = m_nam.post(request, body.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_refreshing = false;
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        QString error;
        if (reply->error() == QNetworkReply::NoError && json.contains(QLatin1String("access_token"))) {
            m_accessToken = json.value(QLatin1String("access_token")).toString();
            m_accessExpires = QDateTime::currentDateTimeUtc().addSecs(json.value(QLatin1String("expires_in")).toInt(3600));
        } else if (json.value(QLatin1String("error")).toString() == QLatin1String("invalid_grant")) {
            // Revoked, or Google's 7-day limit for apps in testing mode.
            m_refreshToken.clear();
            m_accessToken.clear();
            storeToken({});
            error = i18n("The Google login has expired. Link your account again.");
            Q_EMIT loginExpired();
        } else {
            error = networkError(reply, json);
        }
        const auto waiting = std::exchange(m_waiting, {});
        for (const auto &fn : waiting)
            fn(error.isEmpty() ? m_accessToken : QString(), error);
    });
}

void GoogleClient::getJson(const QUrl &url, JsonDone done)
{
    withToken([this, url, done = std::move(done)](const QString &token, const QString &error) {
        if (!error.isEmpty()) {
            done({}, error);
            return;
        }
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
        QNetworkReply *reply = m_nam.get(request);
        connect(reply, &QNetworkReply::finished, this, [reply, done] {
            reply->deleteLater();
            const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
            if (reply->error() != QNetworkReply::NoError)
                done(json, networkError(reply, json));
            else
                done(json, {});
        });
    });
}

void GoogleClient::getPages(const QUrl &url, QList<QJsonObject> pages, std::function<void(const QList<QJsonObject> &, const QString &)> done)
{
    getJson(url, [this, url, pages = std::move(pages), done = std::move(done)](const QJsonObject &json, const QString &error) mutable {
        if (!error.isEmpty()) {
            done({}, error);
            return;
        }
        pages.append(json);
        const QString next = json.value(QLatin1String("nextPageToken")).toString();
        if (next.isEmpty() || pages.size() >= 20) {
            done(pages, {});
            return;
        }
        QUrl nextUrl = url;
        QUrlQuery query(nextUrl);
        query.removeAllQueryItems(QStringLiteral("pageToken"));
        query.addQueryItem(QStringLiteral("pageToken"), next);
        nextUrl.setQuery(query);
        getPages(nextUrl, std::move(pages), std::move(done));
    });
}

void GoogleClient::fetchCalendars(std::function<void(const QList<CalendarInfo> &, const QString &)> done)
{
    QUrl url(Api + QStringLiteral("/users/me/calendarList"));
    url.setQuery(QStringLiteral("minAccessRole=reader&maxResults=250"));
    getPages(url, {}, [done = std::move(done)](const QList<QJsonObject> &pages, const QString &error) {
        QList<CalendarInfo> calendars;
        for (const QJsonObject &page : pages) {
            const QJsonArray items = page.value(QLatin1String("items")).toArray();
            for (const QJsonValue &v : items) {
                const QJsonObject c = v.toObject();
                CalendarInfo info;
                info.id = c.value(QLatin1String("id")).toString();
                info.name = c.value(QLatin1String("summaryOverride")).toString(c.value(QLatin1String("summary")).toString());
                info.color = c.value(QLatin1String("backgroundColor")).toString();
                // What's ticked in Google Calendar's own list is the default here too.
                info.enabled = c.value(QLatin1String("selected")).toBool() || c.value(QLatin1String("primary")).toBool();
                calendars.append(info);
            }
        }
        done(calendars, error);
    });
}

void GoogleClient::fetchEvents(const CalendarInfo &calendar, const QDateTime &from, const QDateTime &to,
                               std::function<void(const QList<CalendarEvent> &, const QString &)> done)
{
    QUrl url(Api + QStringLiteral("/calendars/") + QString::fromUtf8(QUrl::toPercentEncoding(calendar.id)) + QStringLiteral("/events"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("singleEvents"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("orderBy"), QStringLiteral("startTime"));
    query.addQueryItem(QStringLiteral("maxResults"), QStringLiteral("2500"));
    query.addQueryItem(QStringLiteral("timeMin"), from.toUTC().toString(Qt::ISODate));
    query.addQueryItem(QStringLiteral("timeMax"), to.toUTC().toString(Qt::ISODate));
    url.setQuery(query);
    getPages(url, {}, [calendar, done = std::move(done)](const QList<QJsonObject> &pages, const QString &error) {
        QList<CalendarEvent> events;
        for (const QJsonObject &page : pages)
            events += parseGoogleEvents(page, calendar.id, calendar.color);
        done(events, error);
    });
}

void GoogleClient::setClient(const QString &clientId, const QString &clientSecret)
{
    cancelLink();
    m_clientId = clientId;
    m_clientSecret = clientSecret;
}
