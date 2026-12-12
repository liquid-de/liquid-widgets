// SPDX-License-Identifier: GPL-3.0-or-later
// Liquid Settings → Widgets: LiquidDE's desktop widgets.
// Calendar: the "link your calendar" hint, how many upcoming events to show when today is free, and
// adding the widget to the desktop. Settings live in ~/.config/liquidcalendarrc [Widget]; the widget
// and the top bar follow them live.
// Weather: the location (searched with Open-Meteo's geocoding), the next days, the unit, and adding
// the widget. Settings live in ~/.config/liquidweatherrc [Location] and [Widget].
// Clock: adding the widget (it has no settings: it follows the locale, like the lock screen).

#include <binding.h>
#include <controls.h>
#include <page.h>
#include <system.h>

#include "weather.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QUrlQuery>

#include <memory>

namespace
{
const QColor Tint(255, 149, 0);
const QColor CalendarTint(255, 59, 48);
const QColor WeatherTint(50, 173, 230);
const QColor ClockTint(88, 86, 214);
const QString ConfigFile = QStringLiteral("liquidcalendarrc");
const QString Group = QStringLiteral("Widget");
const QString WeatherConfigFile = QStringLiteral("liquidweatherrc");

// Adds the widget to the primary screen's desktop, near the top-left corner.
const char AddCalendarScript[] = R"JS(
// desktops() can be empty (e.g. without the activity manager); desktopForScreen() isn't.
var target = desktopForScreen(0) || desktops()[0];
if (target) {
    target.addWidget("org.kde.liquidwidgets.calendar", 40, 80, 360, 180);
}
)JS";

const char AddWeatherScript[] = R"JS(
var target = desktopForScreen(0) || desktops()[0];
if (target) {
    target.addWidget("org.kde.liquidwidgets.weather", 420, 80, 170, 170);
}
)JS";

const char AddClockScript[] = R"JS(
var target = desktopForScreen(0) || desktops()[0];
if (target) {
    target.addWidget("org.kde.liquidwidgets.clock", 40, 280, 420, 205);
}
)JS";

QString currentLocation()
{
    const KConfigGroup g = KSharedConfig::openConfig(WeatherConfigFile, KConfig::NoGlobals)->group(QStringLiteral("Location"));
    return g.hasKey("Latitude") ? g.readEntry("Name", QString()) : QString();
}

// One write, so the widget fetches once for the new place.
void setLocation(const Place &place)
{
    KSharedConfig::Ptr cfg = KSharedConfig::openConfig(WeatherConfigFile, KConfig::NoGlobals);
    KConfigGroup g = cfg->group(QStringLiteral("Location"));
    g.writeEntry("Name", place.name, KConfig::Notify);
    g.writeEntry("Latitude", place.latitude, KConfig::Notify);
    g.writeEntry("Longitude", place.longitude, KConfig::Notify);
    cfg->sync();
}

SettingsPage *createWeatherPage(QWidget *parent)
{
    auto *page = new SettingsPage(parent);
    page->addHero(QStringLiteral("weather-few-clouds"), WeatherTint, i18n("Weather"),
                  i18n("The weather where you choose, on a background that looks like the sky there."));

    // --- Location: the current one, and a search for another ---
    Card *location = page->addCard(i18n("Location"), i18n("Weather and place search by Open-Meteo. Only the chosen place's coordinates are sent."));
    auto *current = Controls::secondaryLabel(QString());
    const auto showCurrent = [current] {
        const QString name = currentLocation();
        current->setText(name.isEmpty() ? i18n("Not set") : name);
    };
    showCurrent();
    location->addRow(i18n("Showing the weather for"), current);
    QLineEdit *search = Controls::searchField();
    search->setPlaceholderText(i18n("Search for a city"));
    location->addWidget(search);

    Card *results = page->addCard();
    results->hide();

    auto *network = new QNetworkAccessManager(page);
    auto *debounce = new QTimer(page);
    debounce->setSingleShot(true);
    debounce->setInterval(350);
    auto pending = std::make_shared<QPointer<QNetworkReply>>();

    const auto showResults = [results, search, showCurrent](const QList<Place> &places, const QString &message) {
        results->clear();
        if (places.isEmpty() && message.isEmpty()) {
            results->hide();
            return;
        }
        if (!message.isEmpty())
            results->addRow(message);
        for (const Place &place : places) {
            results->addNavRow(QStringLiteral("mark-location"), WeatherTint, place.name, [place, search, showCurrent] {
                setLocation(place);
                showCurrent();
                // Clearing the search empties the results, this row included: not from inside its click.
                QTimer::singleShot(0, search, [search] {
                    search->clear();
                });
            }, place.detail());
        }
        results->show();
    };

    const auto runSearch = [network, search, pending, showResults] {
        if (*pending)
            (*pending)->abort();
        QUrl url(QStringLiteral("https://geocoding-api.open-meteo.com/v1/search"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("name"), search->text().trimmed());
        query.addQueryItem(QStringLiteral("count"), QStringLiteral("6"));
        query.addQueryItem(QStringLiteral("language"), QLocale().name().section(QLatin1Char('_'), 0, 0));
        url.setQuery(query);
        QNetworkRequest request(url);
        request.setTransferTimeout(15 * 1000);
        QNetworkReply *reply = network->get(request);
        *pending = reply;
        QObject::connect(reply, &QNetworkReply::finished, reply, [reply, showResults] {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::OperationCanceledError)
                return; // a newer search replaced it
            if (reply->error() != QNetworkReply::NoError) {
                showResults({}, i18n("Can't search right now: %1", reply->errorString()));
                return;
            }
            const QList<Place> places = placesFromOpenMeteo(QJsonDocument::fromJson(reply->readAll()).object());
            showResults(places, places.isEmpty() ? i18n("No places found") : QString());
        });
    };
    QObject::connect(debounce, &QTimer::timeout, page, runSearch);
    QObject::connect(search, &QLineEdit::textChanged, page, [debounce, pending, showResults](const QString &text) {
        if (*pending)
            (*pending)->abort();
        if (text.trimmed().size() < 2) {
            debounce->stop();
            showResults({}, QString());
            return;
        }
        debounce->start();
    });
    QObject::connect(search, &QLineEdit::returnPressed, page, [debounce, search, runSearch] {
        if (search->text().trimmed().size() < 2)
            return;
        debounce->stop();
        runSearch();
    });

    // --- How the widget looks ---
    Card *card = page->addCard(i18n("Widget"));
    Switch *forecast = card->addSwitch(i18n("Show the next days"), i18n("The next 4 days under today's weather"));
    Binding::bind(forecast, Cfg{WeatherConfigFile, Group, QStringLiteral("ShowForecast"), false});
    PopupButton *unit = card->addPopup(i18n("Temperature"));
    unit->addItem(i18n("Celsius (°C)"), QStringLiteral("C"));
    unit->addItem(i18n("Fahrenheit (°F)"), QStringLiteral("F"));
    const bool usDefault = QLocale::system().measurementSystem() == QLocale::ImperialUSSystem;
    Binding::bind(unit, Cfg{WeatherConfigFile, Group, QStringLiteral("Unit"), usDefault ? QStringLiteral("F") : QStringLiteral("C")});

    Card *desktop = page->addCard(QString(), i18n("You can also right-click the desktop → Add Widgets… and pick Liquid Weather. Right-click the widget → Change Location… brings you here."));
    auto *add = Controls::button(i18n("Add"));
    QObject::connect(add, &QPushButton::clicked, page, [] {
        Sys::plasmaScript(QString::fromUtf8(AddWeatherScript));
    });
    desktop->addRow(i18n("Add the weather widget to your desktop"), add);

    page->addStretch();
    return page;
}

SettingsPage *createCalendarPage(QWidget *parent)
{
    auto *page = new SettingsPage(parent);
    page->addHero(QStringLiteral("view-calendar"), CalendarTint, i18n("Calendar"),
                  i18n("Today's events from Google Calendar next to this month. When today is free it shows what's coming up."));

    Card *card = page->addCard(i18n("Widget"), i18n("These also apply to the calendar in the top bar's clock menu."));
    Switch *hint = card->addSwitch(i18n("Show “Link your Google Calendar”"),
                                   i18n("When no account is linked; otherwise the widget only shows the month"));
    Binding::bind(hint, Cfg{ConfigFile, Group, QStringLiteral("ShowLinkHint"), true});
    PopupButton *count = card->addPopup(i18n("Upcoming events when today is free"));
    for (int n = 1; n <= 5; ++n)
        count->addItem(QString::number(n), n);
    Binding::bind(count, Cfg{ConfigFile, Group, QStringLiteral("UpcomingCount"), 3});

    Card *account = page->addCard();
    account->addNavRow(QStringLiteral("applications-internet"), QColor(0, 122, 255), i18n("Internet Accounts"), [page] {
        Q_EMIT page->navigateRequested(QStringLiteral("internet-accounts"));
    }, i18n("Link or unlink Google Calendar and choose calendars"));

    Card *desktop = page->addCard(QString(), i18n("You can also right-click the desktop → Add Widgets… and pick Liquid Calendar."));
    auto *add = Controls::button(i18n("Add"));
    QObject::connect(add, &QPushButton::clicked, page, [] {
        Sys::plasmaScript(QString::fromUtf8(AddCalendarScript));
    });
    desktop->addRow(i18n("Add the calendar widget to your desktop"), add);

    page->addStretch();
    return page;
}

SettingsPage *createClockPage(QWidget *parent)
{
    auto *page = new SettingsPage(parent);
    page->addHero(QStringLiteral("preferences-system-time"), ClockTint, i18n("Clock"),
                  i18n("The lock screen's clock on your desktop: the date, and the time in large glass numerals that show your wallpaper through them."));

    Card *desktop = page->addCard(QString(), i18n("You can also right-click the desktop → Add Widgets… and pick Liquid Clock. Resize it to make it bigger."));
    auto *add = Controls::button(i18n("Add"));
    QObject::connect(add, &QPushButton::clicked, page, [] {
        Sys::plasmaScript(QString::fromUtf8(AddClockScript));
    });
    desktop->addRow(i18n("Add the clock widget to your desktop"), add);

    page->addStretch();
    return page;
}
}

class WidgetsPage : public SettingsPage
{
    Q_OBJECT
public:
    WidgetsPage(QObject *parent, const KPluginMetaData &, const QVariantList &)
        : SettingsPage(qobject_cast<QWidget *>(parent))
    {
        addHero(QStringLiteral("view-grid"), Tint, i18n("Widgets"), i18n("LiquidDE's widgets for your desktop."));
        Card *card = addCard();
        card->addNavRow(QStringLiteral("view-calendar"), CalendarTint, i18n("Calendar"), [this] {
            openSubPage(QStringLiteral("calendar"));
        }, i18n("Today's events and the month"));
        card->addNavRow(QStringLiteral("weather-few-clouds"), WeatherTint, i18n("Weather"), [this] {
            openSubPage(QStringLiteral("weather"));
        }, i18n("The weather where you choose"));
        card->addNavRow(QStringLiteral("preferences-system-time"), ClockTint, i18n("Clock"), [this] {
            openSubPage(QStringLiteral("clock"));
        }, i18n("The lock screen's clock"));
        addStretch();
    }

    SettingsPage *createSubPage(const QString &id) override
    {
        if (id == QLatin1String("calendar"))
            return createCalendarPage(this);
        if (id == QLatin1String("weather"))
            return createWeatherPage(this);
        if (id == QLatin1String("clock"))
            return createClockPage(this);
        return nullptr;
    }
};

K_PLUGIN_CLASS_WITH_JSON(WidgetsPage, "widgets.json")

#include "widgets.moc"
