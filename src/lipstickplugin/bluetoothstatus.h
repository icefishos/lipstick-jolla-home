// SPDX-License-Identifier: LGPL-2.1-only

#ifndef BLUETOOTHSTATUS_H
#define BLUETOOTHSTATUS_H

#include <QBasicTimer>
#include <QMap>
#include <QObject>
#include <QStringList>

#include <BluezQt/Adapter>
#include <BluezQt/Device>
#include <BluezQt/Manager>

class BluetoothStatus : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path CONSTANT)
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(bool powered READ isPowered NOTIFY poweredChanged)
    Q_PROPERTY(bool enabled READ isPowered NOTIFY poweredChanged)
    Q_PROPERTY(QStringList connectedDeviceNames READ connectedDeviceNames NOTIFY connectedDeviceNamesChanged)
public:
    explicit BluetoothStatus(QObject *parent = 0);
    ~BluetoothStatus();

    QString path() const;
    bool isConnected() const;
    bool isPowered() const;
    QStringList connectedDeviceNames() const;

    static BluezQt::ManagerPtr defaultManager();

signals:
    void connectedChanged();
    void poweredChanged();
    void connectedDeviceNamesChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    void usableAdapterChanged(BluezQt::AdapterPtr adapter)
    {
        if (m_adapter != adapter) {
            if (m_adapter) {
                disconnect(m_adapter.data(), &BluezQt::Adapter::connectedChanged,
                           this, &BluetoothStatus::updateConnected);
                disconnect(m_adapter.data(), &BluezQt::Adapter::poweredChanged,
                           this, &BluetoothStatus::updatePowered);
            }

            m_adapter = adapter;

            if (m_adapter) {
                connect(m_adapter.data(), &BluezQt::Adapter::connectedChanged,
                        this, &BluetoothStatus::updateConnected);
                connect(m_adapter.data(), &BluezQt::Adapter::poweredChanged,
                        this, &BluetoothStatus::updatePowered);
            }

            resetDevices();
            updateConnected();
            updatePowered();
        }
    }

    void updateConnected()
    {
        const bool connected = m_adapter && m_adapter->isConnected() && m_adapter->isPowered();
        if (m_connected != connected) {
            m_timer.stop();
            m_connected = connected;
            resetDevices();
            emit connectedChanged();
        }
    }

    void updatePowered()
    {
        const bool powered = m_adapter && m_adapter->isPowered();
        if (m_powered != powered) {
            m_powered = powered;
            updateConnected();
            emit poweredChanged();
        }
    }

    void resetDevices()
    {
        m_devices.clear();
        if (m_connected && m_queried) {
            queryDevices();
        } else {
            update();
        }
    }

    void queryDevices()
    {
        for (const BluezQt::DevicePtr &device : m_manager->devices()) {
            if (device->isConnected()) {
                m_devices.insert(device->ubi(), device);
            }
        }
        update();

        if (!m_queried) {
            m_queried = true;
            connect(m_manager.data(), &BluezQt::Manager::deviceAdded,
                    this, &BluetoothStatus::deviceAdded);
            connect(m_manager.data(), &BluezQt::Manager::deviceRemoved,
                    this, &BluetoothStatus::deviceRemoved);
            connect(m_manager.data(), &BluezQt::Manager::deviceChanged,
                    this, &BluetoothStatus::deviceChanged);
        }
    }

    void deviceAdded(BluezQt::DevicePtr device)
    {
        if (m_connected && device->isConnected()) {
            m_devices.insert(device->ubi(), device);
            scheduleUpdate();
        }
    }

    void deviceRemoved(BluezQt::DevicePtr device)
    {
        if (m_connected) {
            auto it = m_devices.find(device->ubi());
            if (it != m_devices.end()) {
                m_devices.erase(it);
                scheduleUpdate();
            }
        }
    }

    void deviceChanged(BluezQt::DevicePtr device)
    {
        if (m_connected) {
            if (device->isConnected()) {
                m_devices.insert(device->ubi(), device);
            } else {
                auto it = m_devices.find(device->ubi());
                if (it == m_devices.end()) {
                    return;
                }
                m_devices.erase(it);
            }
            scheduleUpdate();
        }
    }

    void scheduleUpdate()
    {
        if (!m_timer.isActive()) {
            m_timer.start(200, this);
        }
    }

    void update()
    {
        m_timer.stop();

        QStringList names;
        for (const BluezQt::DevicePtr &device : m_devices) {
            names.append(device->name());
        }
        if (m_names != names) {
            m_names = names;
            if (m_queried) {
                emit connectedDeviceNamesChanged();
            }
        }
    }

    QMap<QString, BluezQt::DevicePtr> m_devices;
    BluezQt::ManagerPtr m_manager;
    BluezQt::AdapterPtr m_adapter;
    QStringList m_names;
    QBasicTimer m_timer;
    bool m_connected;
    bool m_powered;
    bool m_queried;
};

#endif
