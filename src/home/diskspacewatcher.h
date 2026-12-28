// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QHash>
#include <QObject>
#include <QPair>
#include <QString>

class NotificationManager;

class DiskSpaceWatcher : public QObject
{
    Q_OBJECT

public:
    explicit DiskSpaceWatcher(QObject *parent = nullptr);
    ~DiskSpaceWatcher() override;

    enum State { Undefined = -1, Normal, Warning };
    Q_ENUM(State)

    enum Cause { None, DiskMonitor, Quota };
    Q_ENUM(Cause)

private slots:
    void handleDiskMonitorWarning(const QString &path, int state);
    void handleQuotaWarning(quint32 quotaType, quint64 excessId, quint32 warningType,
                            quint32 devMajor, quint32 devMinor, quint64 causedId);
    void notificationClosed(uint id, uint reason);

private:
    void updateState(const QString &path, int state, Cause cause);
    void showWarning();
    void closeWarning();
    void checkQuota(const QString &path);
    void initializeQuota();

    NotificationManager *m_notifications;
    uint m_notificationId;
    QHash<QString, int> m_warnings;
    QHash<QPair<quint32, quint32>, QString> m_devices;
};
