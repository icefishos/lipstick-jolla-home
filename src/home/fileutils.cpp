// SPDX-License-Identifier: LGPL-2.1-only

#include "fileutils.h"

#include <QDateTime>
#include <QLocale>

QString FileUtils::uniqueFileName(const QString &path, const QString &base)
{
    QDir directory(path);
    const QString namePattern = base.arg(QLocale::c().toString(
            QDateTime::currentDateTime(), QString::fromLatin1("yyyyMMdd_HHmmss_%1")));

    for (qlonglong number = 1; ; ++number) {
        const QString name = namePattern.arg(number, 3, 10, QChar('0'));
        if (!directory.exists(name))
            return name;
    }
}
