// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QVariantMap>

namespace UDisks2 {

using InterfacePropertyMap = QMap<QString, QVariantMap>;

}

Q_DECLARE_METATYPE(UDisks2::InterfacePropertyMap)

class StorageDeviceListener : public QObject
{
    Q_OBJECT

public:
    explicit StorageDeviceListener(QObject *parent = nullptr);
    ~StorageDeviceListener() override;

signals:
    void deviceAdded(QVariantMap device);

private slots:
    void interfacesAdded(const QDBusObjectPath &objectPath, const UDisks2::InterfacePropertyMap &interfaces);
    void interfacesRemoved(const QDBusObjectPath &objectPath, const QStringList &interfaces);

private:
    QMap<QString, QVariantMap> m_drives;
    QMap<QString, QVariantMap> m_devices;
};
