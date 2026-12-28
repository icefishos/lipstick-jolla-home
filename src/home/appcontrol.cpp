// SPDX-License-Identifier: LGPL-2.1-only

#include "appcontrol.h"

#include <QDebug>
#include <QSettings>
#include <QVariant>

AppControl::AppControl(QObject *parent)
    : QObject(parent)
{
    QSettings settings("/usr/share/lipstick/lipstick.conf", QSettings::IniFormat);
    const QVariant applications = settings.value("SystemApplications/list");
    m_systemApplications = applications.toStringList();
    if (m_systemApplications.isEmpty())
        qWarning() << "AppControl::AppControl(QObject*)" << "List of uninstallable apps is empty";
}

bool AppControl::isUninstallable(QString desktopPath) const
{
    return !m_systemApplications.isEmpty() && !m_systemApplications.contains(desktopPath);
}
