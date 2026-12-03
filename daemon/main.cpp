// SPDX-License-Identifier: GPL-3.0-or-later
// liquid-calendard: syncs Google Calendar for LiquidDE and serves the events on the session bus
// as org.liquidde.Calendar. Started on demand by D-Bus activation.
#include "calendarservice.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>

#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("liquid-calendard"));
    KLocalizedString::setApplicationDomain("liquid-widgets");

    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        std::fprintf(stderr, "liquid-calendard: no session bus\n");
        return 1;
    }
    CalendarService service;
    if (!bus.registerObject(QStringLiteral("/Calendar"), &service, QDBusConnection::ExportScriptableContents)
        || !bus.registerService(QStringLiteral("org.liquidde.Calendar"))) {
        std::fprintf(stderr, "liquid-calendard: already running\n");
        return 0;
    }
    service.start();
    return app.exec();
}
