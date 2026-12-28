// SPDX-License-Identifier: LGPL-2.1-only

#include "jollasysteminfo.h"

#include "launchermatching.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QQuickItem>
#include <QWaylandSurface>
#include <lipstickcompositorwindow.h>
#include <lipsticksurfaceinterface.h>
#include <mdesktopentry.h>

JollaSystemInfo::JollaSystemInfo(QObject *parent)
    : QObject(parent)
{
}

void JollaSystemInfo::adjustOOMScore(int score, QQuickItem *window)
{
    auto *compositorWindow = qobject_cast<LipstickCompositorWindow *>(window);
    if (!compositorWindow)
        return;

    LipstickOomScoreOp operation(score);
    if (compositorWindow->surface()->sendInterfaceOp(operation))
        return;

    const QByteArray path = QByteArray("/proc/") + QByteArray::number(int(compositorWindow->processId()))
            + "/oom_score_adj";
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("Unable to open %s for reading", path.constData());
        return;
    }

    bool parsed;
    const int current = file.readAll().trimmed().toInt(&parsed);
    if (current < -50)
        return;
    if (!parsed)
        qWarning("Failed to parse the oom score for %s, assuming '0'", path.constData());

    file.close();
    if (file.open(QIODevice::WriteOnly))
        file.write(QByteArray::number(score));
    else
        qWarning("Unable to open %s for writing", path.constData());
}

QString JollaSystemInfo::desktopNameForPid(int pid)
{
    QString name;
    QStringList arguments = processCommandLine(pid);
    if (!arguments.isEmpty()) {
        const QString fileName = QFileInfo(arguments.first()).fileName();
        MDesktopEntry entry("/usr/share/applications/" + fileName + ".desktop");
        if (entry.isValid())
            name = entry.name();
    }
    return name;
}

QString desktopFileForPid(int pid)
{
    QString name;
    QStringList arguments = processCommandLine(pid);
    if (!arguments.isEmpty()) {
        const QString fileName = QFileInfo(arguments.first()).fileName();
        MDesktopEntry entry("/usr/share/applications/" + fileName + ".desktop");
        if (entry.isValid())
            name = entry.fileName();
    }
    return name;
}

bool JollaSystemInfo::itemAcceptsInputMethod(QQuickItem *item)
{
    if (!item)
        return false;
    if (item->flags().testFlag(QQuickItem::ItemAcceptsInputMethod))
        return true;
    if (auto *window = qobject_cast<LipstickCompositorWindow *>(item))
        return !window->isInProcess();
    return false;
}
