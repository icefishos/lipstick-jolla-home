// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>

class QDBusPendingCallWatcher;

class TimedStatus : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool alarmPresent READ alarmPresent NOTIFY alarmPresentChanged)

public:
    explicit TimedStatus(QObject *parent = nullptr);
    ~TimedStatus() override;

    bool alarmPresent() const;

signals:
    void alarmPresentChanged();

private slots:
    void timedAlarmPresentChanged(bool present);

private:
    void initialAlarmPresent(QDBusPendingCallWatcher *watcher);

    bool m_alarmPresent = false;
};
