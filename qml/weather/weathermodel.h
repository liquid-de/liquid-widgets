// SPDX-License-Identifier: GPL-3.0-or-later
// WeatherModel: what the weather widget shows. Fetches the forecast for the location chosen in
// Liquid Settings → Widgets → Weather from Open-Meteo, keeps the last one cached for offline
// starts, and follows ~/.config/liquidweatherrc live.
#pragma once

#include "weather.h"

#include <KConfigWatcher>

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration>

class QNetworkReply;

class WeatherModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // Settings from liquidweatherrc.
    Q_PROPERTY(bool hasLocation READ hasLocation NOTIFY settingsChanged)
    Q_PROPERTY(QString locationName READ locationName NOTIFY settingsChanged)
    Q_PROPERTY(bool showForecast READ showForecast NOTIFY settingsChanged)
    // A forecast is there to show (maybe a cached one while offline).
    Q_PROPERTY(bool ready READ ready NOTIFY weatherChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY loadingChanged)
    // Whole degrees in the chosen unit.
    Q_PROPERTY(int temperature READ temperature NOTIFY weatherChanged)
    Q_PROPERTY(int high READ high NOTIFY weatherChanged)
    Q_PROPERTY(int low READ low NOTIFY weatherChanged)
    Q_PROPERTY(QString condition READ condition NOTIFY weatherChanged)
    Q_PROPERTY(QString iconName READ iconName NOTIFY weatherChanged)
    // See skyFor() in weather.h: "clear-day", "dusk", "rain-night", …
    Q_PROPERTY(QString sky READ sky NOTIFY weatherChanged)
    // The next days after today: [{day: "Thu", iconName, high, low}].
    Q_PROPERTY(QVariantList days READ days NOTIFY weatherChanged)

public:
    explicit WeatherModel(QObject *parent = nullptr);

    bool hasLocation() const { return m_hasLocation; }
    QString locationName() const { return m_locationName; }
    bool showForecast() const { return m_showForecast; }
    bool ready() const { return m_weather.isValid(); }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    int temperature() const { return m_temperature; }
    int high() const { return m_high; }
    int low() const { return m_low; }
    QString condition() const { return m_condition; }
    QString iconName() const { return m_iconName; }
    QString sky() const { return m_sky; }
    QVariantList days() const { return m_days; }

    Q_INVOKABLE void refresh();
    // Opens Liquid Settings at a page.
    Q_INVOKABLE void openSettings(const QString &page = QStringLiteral("widgets/weather"));

Q_SIGNALS:
    void settingsChanged();
    void weatherChanged();
    void loadingChanged();

private:
    void readSettings();
    void scheduleFetch();
    void fetch();
    void loadCache();
    void setWeather(const QJsonObject &json);
    void rebuild();
    QString cacheFile() const;

    bool m_hasLocation = false;
    QString m_locationName;
    double m_latitude = 0;
    double m_longitude = 0;
    bool m_fahrenheit = false;
    bool m_showForecast = false;

    Weather m_weather;
    bool m_loading = false;
    QString m_error;
    int m_temperature = 0;
    int m_high = 0;
    int m_low = 0;
    QString m_condition;
    QString m_iconName;
    QString m_sky = QStringLiteral("clear-day");
    QVariantList m_days;

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QTimer m_refresh; // every 15 minutes, or a minute after a failure
    QTimer m_fetchSoon; // coalesces setting changes into one fetch
    QTimer m_tick; // the sky moves on by itself: dawn, dusk, night
    KConfigWatcher::Ptr m_watcher;
};
