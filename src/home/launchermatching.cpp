// SPDX-License-Identifier: LGPL-2.1-only

#include "launchermatching.h"

#include "jollasysteminfo.h"

#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QWaylandSurface>
#include <launcheritem.h>
#include <lipstickcompositorwindow.h>

QStringList processCommandLine(int pid)
{
    QStringList arguments;
    const QString path = QString("/proc/%1/cmdline").arg(QString::number(pid));
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray commandLine = file.readAll();
        foreach (const QByteArray &argument, commandLine.split('\0')) {
            const QString text = QString::fromUtf8(argument);
            if (text.length() > 2)
                arguments.append(text);
        }
    }
    return arguments;
}

int scoreCommandForPid(int pid, const QString &command, bool ignoreInvoker)
{
    const QStringList actual = processCommandLine(pid);
    if (actual.isEmpty())
        return -1;

    const QStringList expected = command.split(QRegularExpression("\\s+"));
    int score = 0;
    bool sailjail = false;
    bool skipArgument = false;

    foreach (const QString &argument, expected) {
        if (sailjail && (argument == QLatin1String("-a") || argument == QLatin1String("-p"))) {
            skipArgument = true;
            continue;
        }
        if (skipArgument || argument.length() <= 2 || argument.startsWith('-')) {
            skipArgument = false;
            continue;
        }
        if (!sailjail && argument == QLatin1String("/usr/bin/sailjail"))
            sailjail = true;
        if (argument == QLatin1String("invoker") || argument == QLatin1String("/usr/bin/invoker")
                || argument == QLatin1String("/usr/bin/sailjail")
                || argument == QLatin1String("sailfish-qml")
                || argument == QLatin1String("/usr/bin/sailfish-qml")) {
            if (ignoreInvoker)
                return -1;
            continue;
        }

        foreach (const QString &current, actual) {
            const QStringRef basename = current.midRef(current.lastIndexOf('/') + 1);
            if (argument == current || argument == basename)
                score += argument.length();
        }
    }

    return score;
}

int JollaSystemInfo::matchingPidForCommand(QVariant pids, const QString &command, bool ignoreInvoker)
{
    if (pids.type() == QVariant::Invalid) {
        QVariantList processes;
        QDirIterator entries("/proc", QStringList() << "0*" << "1*" << "2*" << "3*" << "4*"
                             << "5*" << "6*" << "7*" << "8*" << "9*", QDir::Dirs);
        while (entries.hasNext())
            processes.append(QVariant(entries.next().mid(6)));
        pids = QVariant(processes);
    }

    if (pids.canConvert(QVariant::List)) {
        int bestPid = -1;
        int bestScore = 0;
        foreach (const QVariant pid, pids.toList()) {
            const int score = scoreCommandForPid(pid.toInt(), command, ignoreInvoker);
            if (score > bestScore) {
                bestScore = score;
                bestPid = pid.toInt();
            }
        }
        return bestPid;
    }

    if (pids.canConvert(QVariant::Int) && scoreCommandForPid(pids.toInt(), command, ignoreInvoker) > 3)
        return pids.toInt();
    return -1;
}

bool JollaSystemInfo::isWindowForLauncherItem(LipstickCompositorWindow *window, LauncherItem *item)
{
    if (!window || !item)
        return false;

    const QString package = item->readValue(QStringLiteral("X-apkd-packageName"));
    if (!package.isEmpty()) {
        if (QWaylandSurface *surface = window->surface())
            return package == surface->className();
        return false;
    }

    return matchingPidForCommand(QVariant(window->processId()), item->exec(), false) > 0;
}
