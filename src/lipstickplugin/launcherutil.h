// SPDX-License-Identifier: LGPL-2.1-only

#ifndef LAUNCHERUTIL_H
#define LAUNCHERUTIL_H

#include <QObject>

class LauncherUtil : public QObject
{
    Q_OBJECT
public:
    explicit LauncherUtil(QObject *parent = 0) : QObject(parent) {}

public slots:
    QString resolveIconPath(const QString &iconId) const;
};

#endif
