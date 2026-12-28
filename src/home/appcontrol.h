// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QStringList>

class AppControl : public QObject
{
    Q_OBJECT

public:
    explicit AppControl(QObject *parent = nullptr);

    Q_INVOKABLE bool isUninstallable(QString desktopPath) const;

private:
    QStringList m_systemApplications;
};
