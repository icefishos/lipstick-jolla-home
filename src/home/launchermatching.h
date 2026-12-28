// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QStringList>

QStringList processCommandLine(int pid);
QString desktopFileForPid(int pid);
int scoreCommandForPid(int pid, const QString &command, bool ignoreInvoker);
