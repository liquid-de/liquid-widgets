// SPDX-License-Identifier: GPL-3.0-or-later
// The weather widget's data: Open-Meteo parsing, conditions, icons and which sky to paint.
#include "weather.h"

#include <QFile>
#include <QJsonDocument>
#include <QTest>
#include <QTimeZone>

namespace
{
QJsonObject load(const char *name)
{
    QFile file(QStringLiteral(DATA_DIR "/") + QString::fromLatin1(name));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("can't open %s", name);
    return QJsonDocument::fromJson(file.readAll()).object();
}

// Helsinki time (UTC+2), as in the forecast file.
QDateTime helsinki(int day, int hour, int minute = 0)
{
    return QDateTime(QDate(2026, 12, day), QTime(hour, minute), QTimeZone::fromSecondsAheadOfUtc(7200));
}
}

class WeatherTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parsesForecast()
    {
        const Weather w = weatherFromOpenMeteo(load("open-meteo-forecast.json"));
        QVERIFY(w.isValid());
        QCOMPARE(w.temperature, 11.6);
        QCOMPARE(w.code, 1);
        QCOMPARE(w.wind, 33.1);
        QVERIFY(w.isDay);
        QCOMPARE(w.days.size(), 5);
        QCOMPARE(w.days[0].date, QDate(2026, 12, 5));
        QCOMPARE(w.days[0].high, 12.4);
        QCOMPARE(w.days[3].low, -6.5);
        QCOMPARE(w.days[0].sunrise, helsinki(5, 9, 12));
        QCOMPARE(w.days[0].sunset.toUTC(), QDateTime(QDate(2026, 12, 5), QTime(13, 13), QTimeZone::UTC));
    }

    void dayAndNightAtTheLocation()
    {
        const Weather w = weatherFromOpenMeteo(load("open-meteo-forecast.json"));
        QVERIFY(w.isDayAt(helsinki(5, 12)));
        QVERIFY(!w.isDayAt(helsinki(5, 20)));
        QVERIFY(!w.isDayAt(helsinki(6, 8)));
        // 23:30 UTC on the 5th is already the 6th in Helsinki.
        QCOMPARE(w.dayOf(QDateTime(QDate(2026, 12, 5), QTime(23, 30), QTimeZone::UTC)).date, QDate(2026, 12, 6));
    }

    void emptyOrBrokenForecast()
    {
        QVERIFY(!weatherFromOpenMeteo({}).isValid());
        QVERIFY(!weatherFromOpenMeteo(QJsonObject{{QStringLiteral("error"), true}}).isValid());
    }

    void parsesPlaces()
    {
        const QList<Place> places = placesFromOpenMeteo(load("open-meteo-search.json"));
        QCOMPARE(places.size(), 3);
        QCOMPARE(places[0].name, QStringLiteral("London"));
        QCOMPARE(places[0].detail(), QStringLiteral("England, United Kingdom"));
        QCOMPARE(places[1].detail(), QStringLiteral("Ontario, Canada"));
        QCOMPARE(places[1].longitude, -81.23304);
        // A region named like the place isn't repeated.
        QCOMPARE(places[2].detail(), QStringLiteral("Singapore"));
        QVERIFY(placesFromOpenMeteo(QJsonObject{{QStringLiteral("generationtime_ms"), 1}}).isEmpty());
    }

    void conditions()
    {
        QCOMPARE(conditionLabel(0, true), QStringLiteral("Sunny"));
        QCOMPARE(conditionLabel(0, false), QStringLiteral("Clear"));
        QCOMPARE(conditionLabel(2, true), QStringLiteral("Partly Cloudy"));
        QCOMPARE(conditionLabel(65, true), QStringLiteral("Heavy Rain"));
        QCOMPARE(conditionLabel(95, false), QStringLiteral("Thunderstorms"));
        // Wind only renames clear and cloudy weather.
        QCOMPARE(conditionLabel(3, true, 35), QStringLiteral("Breezy"));
        QCOMPARE(conditionLabel(0, true, 50), QStringLiteral("Windy"));
        QCOMPARE(conditionLabel(63, true, 50), QStringLiteral("Rain"));
    }

    void icons()
    {
        QCOMPARE(weatherIcon(0, true), QStringLiteral("weather-clear-symbolic"));
        QCOMPARE(weatherIcon(0, false), QStringLiteral("weather-clear-night-symbolic"));
        QCOMPARE(weatherIcon(1, false, 40), QStringLiteral("weather-few-clouds-wind-night-symbolic"));
        QCOMPARE(weatherIcon(3, false), QStringLiteral("weather-overcast-symbolic"));
        QCOMPARE(weatherIcon(81, false), QStringLiteral("weather-showers-night-symbolic"));
        QCOMPARE(weatherIcon(95, true), QStringLiteral("weather-storm-day-symbolic"));
        QCOMPARE(weatherIcon(99, true), QStringLiteral("weather-hail-symbolic"));
        QCOMPARE(weatherIcon(1234, true), QStringLiteral("weather-none-available-symbolic"));
    }

    void skies()
    {
        const Weather w = weatherFromOpenMeteo(load("open-meteo-forecast.json"));
        const WeatherDay today = w.days[0];
        QCOMPARE(skyFor(0, true, helsinki(5, 12), today), QStringLiteral("clear-day"));
        QCOMPARE(skyFor(0, false, helsinki(5, 22), today), QStringLiteral("clear-night"));
        QCOMPARE(skyFor(2, true, helsinki(5, 12), today), QStringLiteral("partly-cloudy-day"));
        QCOMPARE(skyFor(3, false, helsinki(5, 22), today), QStringLiteral("cloudy-night"));
        QCOMPARE(skyFor(45, true, helsinki(5, 12), today), QStringLiteral("fog"));
        QCOMPARE(skyFor(61, false, helsinki(5, 22), today), QStringLiteral("rain-night"));
        QCOMPARE(skyFor(73, true, helsinki(5, 12), today), QStringLiteral("snow"));
        // Around sunrise (09:12) and sunset (15:13), when the sky is clear enough to see it.
        QCOMPARE(skyFor(0, true, helsinki(5, 9, 30), today), QStringLiteral("dawn"));
        QCOMPARE(skyFor(1, false, helsinki(5, 8, 40), today), QStringLiteral("dawn"));
        QCOMPARE(skyFor(0, false, helsinki(5, 15, 40), today), QStringLiteral("dusk"));
        QCOMPARE(skyFor(0, true, helsinki(5, 10, 0), today), QStringLiteral("clear-day"));
        QCOMPARE(skyFor(3, true, helsinki(5, 9, 30), today), QStringLiteral("cloudy-day"));
        QCOMPARE(skyFor(95, true, helsinki(5, 15, 10), today), QStringLiteral("storm"));
    }
};

QTEST_GUILESS_MAIN(WeatherTest)

#include "weathertest.moc"
