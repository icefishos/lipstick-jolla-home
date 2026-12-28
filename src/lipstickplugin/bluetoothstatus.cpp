// SPDX-License-Identifier: LGPL-2.1-only

#include "bluetoothstatus.h"

#include <QDebug>
#include <QTimerEvent>
#include <QWeakPointer>

#include <BluezQt/InitManagerJob>

BluezQt::ManagerPtr BluetoothStatus::defaultManager()
{
    static QWeakPointer<BluezQt::Manager> weakManager;

    BluezQt::ManagerPtr manager = weakManager.toStrongRef();
    if (!manager) {
        manager = BluezQt::ManagerPtr::create();
        weakManager = manager;

        if (BluezQt::InitManagerJob *job = manager->init()) {
            job->start();
            connect(job, &BluezQt::InitManagerJob::result, [](BluezQt::InitManagerJob *job) {
                if (job->error()) {
                    qWarning() << "Bluetooth manager could not be initialized:" << job->errorText();
                }
            });
        }
    }
    return manager;
}

BluetoothStatus::BluetoothStatus(QObject *parent)
    : QObject(parent)
    , m_manager(defaultManager())
    , m_connected(false)
    , m_powered(false)
    , m_queried(false)
{
    connect(m_manager.data(), &BluezQt::Manager::usableAdapterChanged,
            this, &BluetoothStatus::usableAdapterChanged);
    usableAdapterChanged(m_manager->usableAdapter());
}

BluetoothStatus::~BluetoothStatus()
{
}

QString BluetoothStatus::path() const
{
    return QStringLiteral("system_settings/connectivity/bluetooth/enable_switch");
}

bool BluetoothStatus::isConnected() const
{
    return m_connected;
}

bool BluetoothStatus::isPowered() const
{
    return m_powered;
}

QStringList BluetoothStatus::connectedDeviceNames() const
{
    if (!m_queried) {
        const_cast<BluetoothStatus *>(this)->queryDevices();
    }
    return m_names;
}

void BluetoothStatus::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_timer.timerId()) {
        update();
    } else {
        QObject::timerEvent(event);
    }
}
