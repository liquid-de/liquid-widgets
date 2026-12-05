// SPDX-License-Identifier: GPL-3.0-or-later
#include "weathermodel.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkReply>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrlQuery>

#include <cmath>

namespace
{
const QString ConfigFile = QStringLiteral("liquidweatherrc");
constexpr int RefreshMs = 15 * 60 * 1000;
constexpr int RetryMs = 60 * 1000;
// How many days after today the forecast layout lists.
constexpr int ForecastDays = 4;

int whole(double degrees)
{
    return int(std::lround(degrees));
}
}

WeatherModel::WeatherModel(QObject *parent)
    : QObject(parent)
{
    m_refresh.setSingleShot(true);
    connect(&m_refresh, &QTimer::timeout, this, &WeatherModel::fetch);
    m_fetchSoon.setSingleShot(true);
    m_fetchSoon.setInterval(0);
    connect(&m_fetchSoon, &QTimer::timeout, this, &WeatherModel::fetch);
    m_tick.setInterval(60 * 1000);
    connect(&m_tick, &QTimer::timeout, this, &WeatherModel::rebuild);
    m_tick.start();

    m_watcher = KConfigWatcher::create(KSharedConfig::openConfig(ConfigFile, KConfig::NoGlobals));
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this] {
        readSettings();
    });
    readSettings();
    loadCache();
    fetch();
}

void WeatherModel::readSettings()
{
    KSharedConfig::Ptr cfg = KSharedConfig::openConfig(ConfigFile, KConfig::NoGlobals);
    cfg->reparseConfiguration();
    const KConfigGroup location = cfg->group(QStringLiteral("Location"));
    const KConfigGroup widget = cfg->group(QStringLiteral("Widget"));

    const bool hasLocation = location.hasKey("Latitude") && location.hasKey("Longitude");
    const QString name = location.readEntry("Name", QString());
    const double lat = location.readEntry("Latitude", 0.0);
    const double lon = location.readEntry("Longitude", 0.0);
    const bool usDefault = QLocale::system().measurementSystem() == QLocale::ImperialUSSystem;
    const bool fahrenheit = widget.readEntry("Unit", usDefault ? QStringLiteral("F") : QStringLiteral("C")) == QLatin1String("F");
    const bool showForecast = widget.readEntry("ShowForecast", false);

    const bool placeChanged = hasLocation != m_hasLocation || lat != m_latitude || lon != m_longitude;
    const bool unitChanged = fahrenheit != m_fahrenheit;
    if (!placeChanged && !unitChanged && name == m_locationName && showForecast == m_showForecast)
        return;

    m_hasLocation = hasLocation;
    m_locationName = name;
    m_latitude = lat;
    m_longitude = lon;
    m_fahrenheit = fahrenheit;
    m_showForecast = showForecast;
    Q_EMIT settingsChanged();

    if (placeChanged) {
        // Don't keep showing the old place's weather under the new name.
        m_weather = Weather();
        rebuild();
    }
    if (placeChanged || unitChanged)
        scheduleFetch();
}

void WeatherModel::scheduleFetch()
{
    m_fetchSoon.start();
}

QString WeatherModel::cacheFile() const
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/liquid-weather/forecast.json");
}

void WeatherModel::loadCache()
{
    if (!m_hasLocation)
        return;
    QFile file(cacheFile());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject cached = QJsonDocument::fromJson(file.readAll()).object();
    // Only if it's this place and unit.
    const bool same = std::abs(cached.value(QLatin1String("forLatitude")).toDouble() - m_latitude) < 1e-4
        && std::abs(cached.value(QLatin1String("forLongitude")).toDouble() - m_longitude) < 1e-4
        && cached.value(QLatin1String("fahrenheit")).toBool() == m_fahrenheit;
    if (same)
        setWeather(cached.value(QLatin1String("forecast")).toObject());
}

void WeatherModel::refresh()
{
    fetch();
}

void WeatherModel::fetch()
{
    m_refresh.stop();
    if (m_reply) {
        // Replaced by this newer fetch: drop it without treating it as a failure.
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }

    // LIQUID_WEATHER_FAKE=file.json: show that Open-Meteo reply instead (see README).
    const QString fake = qEnvironmentVariable("LIQUID_WEATHER_FAKE");
    if (!fake.isEmpty()) {
        QFile file(fake);
        if (file.open(QIODevice::ReadOnly))
            setWeather(QJsonDocument::fromJson(file.readAll()).object());
        m_refresh.start(RefreshMs);
        return;
    }

    if (!m_hasLocation) {
        if (m_loading || !m_error.isEmpty()) {
            m_loading = false;
            m_error.clear();
            Q_EMIT loadingChanged();
        }
        return;
    }

    QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("latitude"), QString::number(m_latitude, 'f', 4));
    query.addQueryItem(QStringLiteral("longitude"), QString::number(m_longitude, 'f', 4));
    query.addQueryItem(QStringLiteral("current"), QStringLiteral("temperature_2m,weather_code,is_day,wind_speed_10m"));
    query.addQueryItem(QStringLiteral("daily"), QStringLiteral("weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset"));
    query.addQueryItem(QStringLiteral("timezone"), QStringLiteral("auto"));
    query.addQueryItem(QStringLiteral("forecast_days"), QString::number(ForecastDays + 1));
    if (m_fahrenheit)
        query.addQueryItem(QStringLiteral("temperature_unit"), QStringLiteral("fahrenheit"));
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setTransferTimeout(20 * 1000);
    m_reply = m_network.get(request);
    m_loading = true;
    Q_EMIT loadingChanged();

    QNetworkReply *reply = m_reply;
    const double lat = m_latitude;
    const double lon = m_longitude;
    const bool fahrenheit = m_fahrenheit;
    connect(reply, &QNetworkReply::finished, this, [this, reply, lat, lon, fahrenheit] {
        reply->deleteLater();
        m_loading = false;
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        const Weather parsed = weatherFromOpenMeteo(json);
        if (reply->error() != QNetworkReply::NoError || !parsed.isValid()) {
            m_error = json.value(QLatin1String("reason")).toString(reply->errorString());
            Q_EMIT loadingChanged();
            m_refresh.start(RetryMs);
            return;
        }
        m_error.clear();
        Q_EMIT loadingChanged();
        setWeather(json);

        const QString path = cacheFile();
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QJsonDocument(QJsonObject{
                                         {QStringLiteral("forLatitude"), lat},
                                         {QStringLiteral("forLongitude"), lon},
                                         {QStringLiteral("fahrenheit"), fahrenheit},
                                         {QStringLiteral("forecast"), json},
                                     })
                           .toJson(QJsonDocument::Compact));
            file.commit();
        }
        m_refresh.start(RefreshMs);
    });
}

void WeatherModel::setWeather(const QJsonObject &json)
{
    const Weather parsed = weatherFromOpenMeteo(json);
    if (!parsed.isValid())
        return;
    m_weather = parsed;
    rebuild();
}

void WeatherModel::rebuild()
{
    const QDateTime now = QDateTime::currentDateTime();
    if (!m_weather.isValid()) {
        m_temperature = m_high = m_low = 0;
        m_condition.clear();
        m_iconName = QStringLiteral("weather-none-available-symbolic");
        m_sky = QStringLiteral("clear-day");
        m_days.clear();
        Q_EMIT weatherChanged();
        return;
    }

    const WeatherDay today = m_weather.dayOf(now);
    const bool isDay = m_weather.isDayAt(now);
    m_temperature = whole(m_weather.temperature);
    // Today's range always includes the temperature right now.
    m_high = std::max(whole(today.high), m_temperature);
    m_low = std::min(whole(today.low), m_temperature);
    m_condition = conditionLabel(m_weather.code, isDay, m_weather.wind);
    m_iconName = weatherIcon(m_weather.code, isDay, m_weather.wind);
    m_sky = skyFor(m_weather.code, isDay, now, today);

    m_days.clear();
    const QLocale locale;
    for (const WeatherDay &d : std::as_const(m_weather.days)) {
        if (d.date <= today.date)
            continue;
        if (m_days.size() == ForecastDays)
            break;
        QString day = locale.dayName(d.date.dayOfWeek(), QLocale::ShortFormat);
        if (!day.isEmpty())
            day[0] = day[0].toUpper(); // "Su", not "su"
        m_days.append(QVariantMap{
            {QStringLiteral("day"), day},
            {QStringLiteral("iconName"), weatherIcon(d.code, true)},
            {QStringLiteral("high"), whole(d.high)},
            {QStringLiteral("low"), whole(d.low)},
        });
    }
    Q_EMIT weatherChanged();
}

void WeatherModel::openSettings(const QString &page)
{
    QProcess::startDetached(QStringLiteral("liquid-settings"), {page});
}
