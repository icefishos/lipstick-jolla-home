// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QVariant>

#include <QObject>

class LauncherItem;
class LipstickCompositorWindow;
class QQuickItem;

class JollaSystemInfo : public QObject
{
    Q_OBJECT

public:
    explicit JollaSystemInfo(QObject *parent = nullptr);

    Q_INVOKABLE static int matchingPidForCommand(QVariant pids, const QString &command, bool ignoreInvoker);
    Q_INVOKABLE static void adjustOOMScore(int score, QQuickItem *window);
    Q_INVOKABLE static QString desktopNameForPid(int pid);
    Q_INVOKABLE static bool isWindowForLauncherItem(LipstickCompositorWindow *window, LauncherItem *item);
    Q_INVOKABLE static bool itemAcceptsInputMethod(QQuickItem *item);
};
