// SPDX-License-Identifier: LGPL-2.1-only

#include "bluetoothrequest.h"

#include <QDebug>

BluetoothRequest::BluetoothRequest(QObject *parent)
    : QObject(parent)
    , m_proxy(0)
{
}

BluetoothRequest::BluetoothRequest(BluetoothRequestProxy *proxy, Type type,
                                   const QString &deviceAddress, QObject *parent)
    : QObject(parent)
    , m_proxy(proxy)
    , m_deviceAddress(deviceAddress)
    , m_type(type)
{
}

BluetoothRequest::~BluetoothRequest()
{
    delete m_proxy;
}

BluetoothRequest::Type BluetoothRequest::type() const
{
    return m_type;
}

QString BluetoothRequest::deviceAddress() const
{
    return m_deviceAddress;
}

void BluetoothRequest::accept(const QVariant &replyValue)
{
    qDebug() << "Accept Bluetooth request from" << m_deviceAddress;
    m_proxy->accept(replyValue);
}

void BluetoothRequest::reject()
{
    qDebug() << "Reject Bluetooth request from" << m_deviceAddress;
    m_proxy->reject();
}

void BluetoothRequest::cancel()
{
    qDebug() << "Cancel Bluetooth request from" << m_deviceAddress;
    m_proxy->cancel();
}
