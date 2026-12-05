// SPDX-License-Identifier: GPL-3.0-or-later
#include "weather.h"

#include <KLocalizedString>

#include <QJsonArray>
#include <QTimeZone>

#include <cmath>

namespace
{
constexpr double BreezyKmh = 30;
constexpr double WindyKmh = 45;
constexpr qint64 TwilightSecs = 40 * 60;

enum class Kind { Clear, MostlyClear, PartlyCloudy, Cloudy, Fog, Drizzle, Rain, Showers, FreezingRain, Snow, SnowShowers, Storm, Unknown };

// WMO weather interpretation codes, as Open-Meteo uses them.
Kind kindOf(int code)
{
    switch (code) {
    case 0: return Kind::Clear;
    case 1: return Kind::MostlyClear;
    case 2: return Kind::PartlyCloudy;
    case 3: return Kind::Cloudy;
    case 45: case 48: return Kind::Fog;
    case 51: case 53: case 55: return Kind::Drizzle;
    case 61: case 63: case 65: return Kind::Rain;
    case 80: case 81: case 82: return Kind::Showers;
    case 56: case 57: case 66: case 67: return Kind::FreezingRain;
    case 71: case 73: case 75: case 77: return Kind::Snow;
    case 85: case 86: return Kind::SnowShowers;
    case 95: case 96: case 99: return Kind::Storm;
    default: return Kind::Unknown;
    }
}

// Open-Meteo's local times ("2026-12-05T09:12", with timezone=auto) at the location's offset.
QDateTime localDateTime(const QJsonValue &v, int utcOffset)
{
    const QString text = v.toString();
    if (text.isEmpty())
        return {};
    QDateTime dt = QDateTime::fromString(text, Qt::ISODate);
    if (!dt.isValid())
        return {};
    return QDateTime(dt.date(), dt.time(), QTimeZone::fromSecondsAheadOfUtc(utcOffset));
}
}

QDateTime Weather::localTime(const QDateTime &now) const
{
    return now.toTimeZone(QTimeZone::fromSecondsAheadOfUtc(utcOffset));
}

WeatherDay Weather::dayOf(const QDateTime &now) const
{
    const QDate date = localTime(now).date();
    for (const WeatherDay &d : days) {
        if (d.date == date)
            return d;
    }
    return days.isEmpty() ? WeatherDay() : days.first();
}

bool Weather::isDayAt(const QDateTime &now) const
{
    const WeatherDay d = dayOf(now);
    if (!d.sunrise.isValid() || !d.sunset.isValid() || d.date != localTime(now).date())
        return isDay;
    return now >= d.sunrise && now < d.sunset;
}

QString Place::detail() const
{
    QStringList parts;
    if (!region.isEmpty() && region != name)
        parts << region;
    if (!country.isEmpty())
        parts << country;
    return parts.join(QStringLiteral(", "));
}

Weather weatherFromOpenMeteo(const QJsonObject &o)
{
    Weather w;
    w.utcOffset = o.value(QLatin1String("utc_offset_seconds")).toInt();
    const QJsonObject current = o.value(QLatin1String("current")).toObject();
    w.temperature = current.value(QLatin1String("temperature_2m")).toDouble();
    w.wind = current.value(QLatin1String("wind_speed_10m")).toDouble();
    w.code = current.value(QLatin1String("weather_code")).toInt(-1);
    w.isDay = current.value(QLatin1String("is_day")).toInt(1) != 0;

    const QJsonObject daily = o.value(QLatin1String("daily")).toObject();
    const QJsonArray dates = daily.value(QLatin1String("time")).toArray();
    const QJsonArray codes = daily.value(QLatin1String("weather_code")).toArray();
    const QJsonArray highs = daily.value(QLatin1String("temperature_2m_max")).toArray();
    const QJsonArray lows = daily.value(QLatin1String("temperature_2m_min")).toArray();
    const QJsonArray sunrises = daily.value(QLatin1String("sunrise")).toArray();
    const QJsonArray sunsets = daily.value(QLatin1String("sunset")).toArray();
    for (qsizetype i = 0; i < dates.size(); ++i) {
        WeatherDay d;
        d.date = QDate::fromString(dates.at(i).toString(), Qt::ISODate);
        if (!d.date.isValid() || highs.at(i).isNull() || lows.at(i).isNull())
            continue;
        d.code = codes.at(i).toInt(-1);
        d.high = highs.at(i).toDouble();
        d.low = lows.at(i).toDouble();
        d.sunrise = localDateTime(sunrises.at(i), w.utcOffset);
        d.sunset = localDateTime(sunsets.at(i), w.utcOffset);
        w.days.append(d);
    }
    return w;
}

QList<Place> placesFromOpenMeteo(const QJsonObject &o)
{
    QList<Place> places;
    const QJsonArray results = o.value(QLatin1String("results")).toArray();
    for (const QJsonValue &v : results) {
        const QJsonObject r = v.toObject();
        Place p;
        p.name = r.value(QLatin1String("name")).toString();
        p.region = r.value(QLatin1String("admin1")).toString();
        p.country = r.value(QLatin1String("country")).toString();
        p.latitude = r.value(QLatin1String("latitude")).toDouble();
        p.longitude = r.value(QLatin1String("longitude")).toDouble();
        if (!p.name.isEmpty())
            places.append(p);
    }
    return places;
}

QString conditionLabel(int code, bool isDay, double windKmh)
{
    const Kind kind = kindOf(code);
    if (kind <= Kind::Cloudy && windKmh >= BreezyKmh)
        return windKmh >= WindyKmh ? i18nc("@info weather", "Windy") : i18nc("@info weather", "Breezy");
    switch (kind) {
    case Kind::Clear: return isDay ? i18nc("@info weather", "Sunny") : i18nc("@info weather", "Clear");
    case Kind::MostlyClear: return isDay ? i18nc("@info weather", "Mostly Sunny") : i18nc("@info weather", "Mostly Clear");
    case Kind::PartlyCloudy: return i18nc("@info weather", "Partly Cloudy");
    case Kind::Cloudy: return i18nc("@info weather", "Cloudy");
    case Kind::Fog: return i18nc("@info weather", "Fog");
    case Kind::Drizzle: return i18nc("@info weather", "Drizzle");
    case Kind::Rain:
        return code == 61 ? i18nc("@info weather", "Light Rain") : code == 65 ? i18nc("@info weather", "Heavy Rain") : i18nc("@info weather", "Rain");
    case Kind::Showers: return code == 82 ? i18nc("@info weather", "Heavy Showers") : i18nc("@info weather", "Showers");
    case Kind::FreezingRain: return i18nc("@info weather", "Freezing Rain");
    case Kind::Snow:
        return code == 71 ? i18nc("@info weather", "Light Snow") : code == 75 ? i18nc("@info weather", "Heavy Snow")
            : code == 77 ? i18nc("@info weather", "Flurries") : i18nc("@info weather", "Snow");
    case Kind::SnowShowers: return i18nc("@info weather", "Snow Showers");
    case Kind::Storm: return i18nc("@info weather", "Thunderstorms");
    case Kind::Unknown: break;
    }
    return QString();
}

QString weatherIcon(int code, bool isDay, double windKmh)
{
    const bool windy = windKmh >= BreezyKmh;
    const QString night = isDay ? QString() : QStringLiteral("-night");
    const QString dayNight = isDay ? QStringLiteral("-day") : QStringLiteral("-night");
    const QString wind = windy ? QStringLiteral("-wind") : QString();
    QString name;
    switch (kindOf(code)) {
    case Kind::Clear: name = QStringLiteral("weather-clear") + wind + night; break;
    case Kind::MostlyClear: name = QStringLiteral("weather-few-clouds") + wind + night; break;
    case Kind::PartlyCloudy: name = QStringLiteral("weather-clouds") + wind + night; break;
    case Kind::Cloudy: name = QStringLiteral("weather-overcast") + wind; break;
    case Kind::Fog: name = QStringLiteral("weather-fog"); break;
    case Kind::Drizzle: name = QStringLiteral("weather-showers-scattered") + dayNight; break;
    case Kind::Rain: name = QStringLiteral("weather-showers"); break;
    case Kind::Showers: name = QStringLiteral("weather-showers") + dayNight; break;
    case Kind::FreezingRain: name = QStringLiteral("weather-freezing-rain") + dayNight; break;
    case Kind::Snow: name = QStringLiteral("weather-snow"); break;
    case Kind::SnowShowers: name = QStringLiteral("weather-snow-scattered") + dayNight; break;
    case Kind::Storm: name = code == 95 ? QStringLiteral("weather-storm") + dayNight : QStringLiteral("weather-hail"); break;
    case Kind::Unknown: name = QStringLiteral("weather-none-available"); break;
    }
    return name + QStringLiteral("-symbolic");
}

QString skyFor(int code, bool isDay, const QDateTime &now, const WeatherDay &day)
{
    const Kind kind = kindOf(code);
    if (kind <= Kind::PartlyCloudy) {
        if (day.sunrise.isValid() && std::abs(now.secsTo(day.sunrise)) <= TwilightSecs)
            return QStringLiteral("dawn");
        if (day.sunset.isValid() && std::abs(now.secsTo(day.sunset)) <= TwilightSecs)
            return QStringLiteral("dusk");
    }
    const auto dn = [isDay](const char *base, bool nightOnly = false) -> QString {
        QString s = QString::fromLatin1(base);
        if (!isDay)
            return s + QStringLiteral("-night");
        return nightOnly ? s : s + QStringLiteral("-day");
    };
    switch (kind) {
    case Kind::Clear:
    case Kind::MostlyClear: return dn("clear");
    case Kind::PartlyCloudy: return dn("partly-cloudy");
    case Kind::Cloudy: return dn("cloudy");
    case Kind::Fog: return dn("fog", true);
    case Kind::Drizzle:
    case Kind::Rain:
    case Kind::Showers:
    case Kind::FreezingRain: return dn("rain", true);
    case Kind::Snow:
    case Kind::SnowShowers: return dn("snow", true);
    case Kind::Storm: return QStringLiteral("storm");
    case Kind::Unknown: break;
    }
    return dn("clear");
}
