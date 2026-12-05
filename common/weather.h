// SPDX-License-Identifier: GPL-3.0-or-later
// The weather widget's data: Open-Meteo's forecast and place search, and the rules for what the
// widget shows (condition, icon, and which sky the background paints).
#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

struct WeatherDay {
    QDate date;
    int code = -1; // WMO weather code
    double high = 0;
    double low = 0;
    QDateTime sunrise; // invalid when the sun doesn't rise or set that day
    QDateTime sunset;
};

struct Weather {
    double temperature = 0;
    double wind = 0; // km/h
    int code = -1;
    bool isDay = true; // as Open-Meteo saw it when fetched
    int utcOffset = 0; // the location's offset from UTC, in seconds
    QList<WeatherDay> days; // today (at the location) first

    bool isValid() const { return code >= 0 && !days.isEmpty(); }
    // `now` at the location, as a time with the location's UTC offset.
    QDateTime localTime(const QDateTime &now) const;
    // The forecast day `now` falls on at the location, or today's (first) entry.
    WeatherDay dayOf(const QDateTime &now) const;
    // Whether the sun is up at `now`, from that day's sunrise and sunset (else Open-Meteo's is_day).
    bool isDayAt(const QDateTime &now) const;
};

struct Place {
    QString name;
    QString region; // state, county, …
    QString country;
    double latitude = 0;
    double longitude = 0;

    // "Uusimaa, Finland"
    QString detail() const;
};

// /v1/forecast with current=temperature_2m,weather_code,is_day,wind_speed_10m and
// daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset.
Weather weatherFromOpenMeteo(const QJsonObject &o);
// Geocoding /v1/search.
QList<Place> placesFromOpenMeteo(const QJsonObject &o);

// "Sunny", "Partly Cloudy", "Rain", … and "Breezy"/"Windy" for a clear or cloudy windy day.
QString conditionLabel(int code, bool isDay, double windKmh = 0);
// A Breeze weather-*-symbolic icon name.
QString weatherIcon(int code, bool isDay, double windKmh = 0);
// Which sky the widget paints: "clear-day", "clear-night", "partly-cloudy-day",
// "partly-cloudy-night", "cloudy-day", "cloudy-night", "fog", "fog-night", "rain", "rain-night",
// "snow", "snow-night", "storm", "dawn" or "dusk". Dawn and dusk are the 40 minutes either side of
// sunrise and sunset, when the sky is clear or partly cloudy.
QString skyFor(int code, bool isDay, const QDateTime &now, const WeatherDay &day);
