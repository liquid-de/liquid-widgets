# Liquid Widgets

Desktop widgets for [LiquidDE](https://github.com/liquid-de/lde). For now there's one:

- **Liquid Calendar**: a macOS-style calendar widget. Today's events from Google Calendar are on
  the left, each with a coloured bar and its time, and this month is on the right with today in a
  red circle. When today is free it shows the next few events instead. Without a linked Google
  account the left side says so, and that hint can be switched off.

The same events show in the [Liquid Shell](https://github.com/liquid-de/liquid-dock) top bar's
clock menu, under its calendar.

## What's in here

| Path | What it is |
|---|---|
| `daemon/` | `liquid-calendard`: signs in to Google, syncs your calendars every 5 minutes and serves the events on D-Bus (`org.liquidde.Calendar`). D-Bus starts it when something first asks. |
| `qml/` | The QML module `org.kde.liquidcalendar` (`CalendarModel`), used by the widget and the top bar |
| `widgets/calendar/` | The Plasma widget `org.kde.liquidwidgets.calendar` |
| `settings/` | Liquid Settings pages: **Internet Accounts** (link Google, choose calendars) and **Widgets → Calendar** (the hint, how many upcoming events, add the widget to the desktop) |
| `common/` | Event JSON, Google's event format and the "today, or what's next" rules |

## Build and install

Needs Qt 6.9+ (with Qt NetworkAuth), KDE Frameworks 6, libplasma and QtKeychain. On Arch:
`qt6-networkauth qtkeychain-qt6 kconfig kcoreaddons ki18n libplasma kirigami extra-cmake-modules`.
The Liquid Settings pages are built when [Liquid Settings](https://github.com/liquid-de/liquid-settings)
is installed.

```sh
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr \
      -DGOOGLE_CLIENT_ID=… -DGOOGLE_CLIENT_SECRET=…
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

Then add a Google sign-in client and link Google in Liquid Settings → Internet Accounts (see
below). To add the widget, use Liquid Settings →
Widgets → Calendar → Add, or right-click the desktop → Add Widgets… → Liquid Calendar.

## Google sign-in

The daemon signs in with OAuth 2 in your browser (PKCE, with a redirect to a one-off port on
127.0.0.1). It only asks to read your calendars (`calendar.readonly`) and your email address. The
login is kept in KWallet (folder "LiquidDE Calendar"), and the events are cached in
`~/.cache/liquid-calendar/events.json`, readable only by you.

LiquidDE doesn't ship a Google client yet, so for now you make your own (it's free, and only you
use it):

1. In the [Google Cloud console](https://console.cloud.google.com/), create a project and enable
   the **Google Calendar API**.
2. Set up the **OAuth consent screen** (Google Auth Platform → Branding/Audience): External, with
   an app name and your email. Under **Audience**, add your own Google account as a test user, or
   set the publishing status to **In production**. In Testing, logins expire after 7 days.
3. Under **Clients → Create client**, pick **Desktop app**.
4. In Liquid Settings → Internet Accounts → **Google sign-in client**, paste the client ID and
   secret and click **Save**, then **Link…** under Google.

Google shows an "unverified app" warning when you sign in: click **Advanced → Go to …** (it's your
own app). The client is saved in `~/.config/liquidcalendarrc` (`ClientId`/`ClientSecret` under
`[Google]`), readable only by you.

A build can also include a client: `-DGOOGLE_CLIENT_ID=… -DGOOGLE_CLIENT_SECRET=…`. For a Desktop
app client Google doesn't treat the secret as secret, but GitHub's push protection still blocks it
in a commit, so pass it at build time rather than committing it. Then everyone shares that client:
until Google verifies the app (calendar access is a "sensitive" scope), people see the
"unverified app" warning and at most 100 people can link an account.

## D-Bus API

`org.liquidde.Calendar`, object `/Calendar`, interface `org.liquidde.Calendar`. Results are JSON
strings.

| Method | |
|---|---|
| `Status() → s` | `{"configured", "clientId", "ownClient", "linked", "linking", "email", "syncing", "lastSync", "error"}` |
| `Link()` / `Unlink()` | Start the browser sign-in / revoke the login and forget it |
| `Calendars() → s` | `[{"id", "name", "color", "enabled"}]` |
| `SetCalendarEnabled(s id, b on)` | Show or hide a calendar's events |
| `Events(s from, s to) → s` | Events of the shown calendars in `[from, to)` (ISO 8601, empty = all synced): `[{"id", "calendarId", "title", "color", "link", "allDay", "start", "end"}]` |
| `Refresh()` | Sync now |
| `SetClient(s id, s secret) → s` | Use this Google OAuth client (empty = the built-in one). Unlinks a linked account. Returns an error message or `""` |
| signal `Changed(s what)` | `"status"`, `"calendars"` or `"events"` |

Settings for the widget (Liquid Settings writes them, and the widget and the top bar follow them
live) are in `~/.config/liquidcalendarrc`, under `[Widget]`: `ShowLinkHint` (default `true`) and
`UpcomingCount` (1–5, default 3).

## Trying it without Google

```sh
pkill -f '(^|/)liquid-calendard$'
LIQUID_CALENDAR_FAKE=autotests/data/fake-calendar.json build/bin/liquid-calendard
```

This serves the events in that file as if an account were linked. In those files, `"+0d 13:30"`
means today at 13:30 and `"+2d"` means an all-day event the day after tomorrow.
`fake-calendar-free-today.json` has nothing today, so you see the upcoming events instead.

## License

GPL-3.0-or-later
