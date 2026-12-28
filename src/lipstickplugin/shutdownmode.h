// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SHUTDOWNMODE_H
#define SHUTDOWNMODE_H

#include <QObject>

class ShutdownMode : public QObject
{
    Q_OBJECT
    Q_ENUMS(ShutdownModeType)
public:
    enum ShutdownModeType {
        Shutdown,
        Reboot,
        UserSwitch,
        UserSwitchFailed
    };
};

#endif
