// SPDX-License-Identifier: LGPL-2.1-only

#include "appblacklist.h"

#include <QDir>
#include <QStandardPaths>
#include <mdesktopentry.h>
#include <sailfishaccesscontrol.h>

AppBlacklist::AppBlacklist(QObject *parent)
    : QObject(parent)
{
    if (sailfish_access_control_hasgroup(geteuid(), "sailfish-system"))
        return;

    QDir directory;
    auto locations = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &location : locations) {
        directory.setPath(location);
        auto files = directory.entryList(QStringList() << QStringLiteral("*.desktop"));
        for (const QString &file : files) {
            const QString path = directory.filePath(file);
            MDesktopEntry entry(path);
            if (entry.contains(QStringLiteral("Desktop Entry/X-apkd-packageName")))
                m_list.append(QVariant(path));
        }
    }
}

QVariantList AppBlacklist::list() const
{
    return m_list;
}
