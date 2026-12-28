// SPDX-License-Identifier: LGPL-2.1-only

#include "launcherutil.h"

#include <QFile>
#include <QStringList>
#include <QUrl>

#include <silicatheme.h>

QString LauncherUtil::resolveIconPath(const QString &iconId) const
{
    for (const QString &directory : Silica::Theme::instance()->launcherIconDirectories()) {
        const QString path = QStringLiteral("%1%2.png").arg(directory).arg(iconId);
        if (QFile::exists(path))
            return QUrl::fromLocalFile(path).toString();
    }
    return QString();
}
