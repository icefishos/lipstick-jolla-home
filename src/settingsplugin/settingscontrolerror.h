#ifndef SETTINGSCONTROLERROR_H
#define SETTINGSCONTROLERROR_H

#include <QObject>

class SettingsControlError : public QObject
{
    Q_OBJECT
    Q_ENUMS(ErrorType)
public:
    enum ErrorType {
        NoError,
        InProgress,
        BlockedByAccessPolicy,
        BlockedByFlightMode,
        NotConnected,
        ConnectionFailed,
        ConnectionSetupRequired,
        NoSimAvailable,
        NoSimActive,
        NoEthernetDevice,
        UnknownError = 1000
    };
};

#endif
