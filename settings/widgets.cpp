// SPDX-License-Identifier: GPL-3.0-or-later
// Liquid Settings → Widgets: LiquidDE's desktop widgets. Calendar: the "link your calendar" hint,
// how many upcoming events to show when today is free, and adding the widget to the desktop.
// Settings live in ~/.config/liquidcalendarrc [Widget]; the widget and the top bar follow them live.

#include <binding.h>
#include <controls.h>
#include <page.h>
#include <system.h>

#include <KLocalizedString>
#include <KPluginFactory>

#include <QPushButton>

namespace
{
const QColor Tint(255, 149, 0);
const QColor CalendarTint(255, 59, 48);
const QString ConfigFile = QStringLiteral("liquidcalendarrc");
const QString Group = QStringLiteral("Widget");

// Adds the widget to the primary screen's desktop, near the top-left corner.
const char AddCalendarScript[] = R"JS(
// desktops() can be empty (e.g. without the activity manager); desktopForScreen() isn't.
var target = desktopForScreen(0) || desktops()[0];
if (target) {
    target.addWidget("org.kde.liquidwidgets.calendar", 40, 80, 360, 180);
}
)JS";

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
        addStretch();
    }

    SettingsPage *createSubPage(const QString &id) override
    {
        return id == QLatin1String("calendar") ? createCalendarPage(this) : nullptr;
    }
};

K_PLUGIN_CLASS_WITH_JSON(WidgetsPage, "widgets.json")

#include "widgets.moc"
