// SPDX-License-Identifier: LGPL-2.1-only

#include "storagedevicelistener.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDebug>
#include <QLoggingCategory>
#include <dbus.h>

Q_LOGGING_CATEGORY(memoryCardLog, "org.sailfishos.lipstick.memorycard", QtWarningMsg)

namespace {

[[maybe_unused]] const QString propertiesChangedSignal = QStringLiteral("PropertiesChanged");
const QString interfacesAddedSignal = QStringLiteral("InterfacesAdded");
[[maybe_unused]] const QString interfacesRemovedSignal = QStringLiteral("InterfacesRemoved");
const QString cryptoBackingDevice = QStringLiteral("CryptoBackingDevice");
const QString driveProperty = QStringLiteral("Drive");

QVariant blockProperty(const QVariantMap &block, const QString &name)
{
    return NemoDBus::demarshallDBusArgument(block.value(name));
}

}

StorageDeviceListener::StorageDeviceListener(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<UDisks2::InterfacePropertyMap>();
    if (!QDBusConnection::systemBus().connect(QLatin1String("org.freedesktop.UDisks2"),
            QLatin1String("/org/freedesktop/UDisks2"),
            QLatin1String("org.freedesktop.DBus.ObjectManager"),
            interfacesAddedSignal, this,
            SLOT(interfacesAdded(QDBusObjectPath, UDisks2::InterfacePropertyMap)))) {
        qCWarning(memoryCardLog) << "Failed to connect to interfaces added signal:"
                   << qPrintable(QDBusConnection::systemBus().lastError().message());
    }
}

StorageDeviceListener::~StorageDeviceListener()
{
}

void StorageDeviceListener::interfacesAdded(const QDBusObjectPath &objectPath,
                                            const UDisks2::InterfacePropertyMap &interfaces)
{
    const QString path = objectPath.path();
    const QString driveInterface = QLatin1String("org.freedesktop.UDisks2.Drive");
    if (interfaces.contains(driveInterface)) {
        m_drives.insert(path, interfaces.value(driveInterface));
        return;
    }

    const QString filesystemInterface = QLatin1String("org.freedesktop.UDisks2.Filesystem");
    const QString encryptedInterface = QLatin1String("org.freedesktop.UDisks2.Encrypted");
    if (!interfaces.contains(filesystemInterface) && !interfaces.contains(encryptedInterface))
        return;

    const QVariantMap block = interfaces.value(QLatin1String("org.freedesktop.UDisks2.Block"));
    if (!block.contains(QStringLiteral("Id")))
        return;

    m_devices.insert(path, block);
    const QString backingPath = blockProperty(block, cryptoBackingDevice).toString();
    QString drivePath;
    if (backingPath == QLatin1String("/")) {
        drivePath = blockProperty(block, driveProperty).toString();
    } else {
        const QVariantMap backingBlock = m_devices.value(backingPath);
        drivePath = blockProperty(backingBlock, driveProperty).toString();
    }
    const QVariantMap drive = m_drives.value(drivePath);

    QVariantMap device;
    device.insert(QStringLiteral("label"), block.value(QStringLiteral("IdLabel"), QString()));
    device.insert(QStringLiteral("size"), block.value(QStringLiteral("Size"), 0));
    device.insert(QStringLiteral("mountable"), interfaces.contains(filesystemInterface));
    device.insert(QStringLiteral("encrypted"), interfaces.contains(encryptedInterface));
    device.insert(QStringLiteral("vendor"), drive.value(QStringLiteral("Vendor"), QString()));
    device.insert(QStringLiteral("model"), drive.value(QStringLiteral("Model"), QString()));
    device.insert(QStringLiteral("connectionBus"), drive.value(QStringLiteral("ConnectionBus"), QString()));
    device.insert(QStringLiteral("objectPath"), path);

    qCInfo(memoryCardLog) << "Storage device added:" << device << "object path:" << path;
    QDBusMessage prompt = QDBusMessage::createMethodCall(QStringLiteral("com.jolla.windowprompt"),
            QStringLiteral("/com/jolla/windowprompt"), QStringLiteral("com.jolla.windowprompt"),
            QStringLiteral("showStorageDevicePrompt"));
    QVariantList arguments;
    arguments.append(device);
    prompt.setArguments(arguments);
    QDBusConnection::sessionBus().call(prompt, QDBus::NoBlock);
}

void StorageDeviceListener::interfacesRemoved(const QDBusObjectPath &objectPath,
                                              const QStringList &)
{
    const QString path = objectPath.path();
    if (m_drives.remove(path))
        qCInfo(memoryCardLog) << "Storage drive" << path << "removed";
    if (m_devices.remove(path))
        qCInfo(memoryCardLog) << "Storage block" << path << "removed";
}
