// SPDX-License-Identifier: LGPL-2.1-only

#ifndef BLUETOOTHREQUEST_H
#define BLUETOOTHREQUEST_H

#include <QObject>
#include <QVariant>

#include <BluezQt/Request>

class BluetoothRequestProxy
{
public:
    virtual ~BluetoothRequestProxy() {}

    virtual void accept(const QVariant &value) const = 0;
    virtual void reject() const = 0;
    virtual void cancel() const = 0;
};

template <typename T>
class BluetoothRequestProxyImpl : public BluetoothRequestProxy
{
public:
    BluetoothRequestProxyImpl(const BluezQt::Request<T> &request) : m_request(request) {}

    void accept(const QVariant &value) const override { m_request.accept(value.value<T>()); }
    void reject() const override { m_request.reject(); }
    void cancel() const override { m_request.cancel(); }

private:
    BluezQt::Request<T> m_request;
};

template <>
class BluetoothRequestProxyImpl<void> : public BluetoothRequestProxy
{
public:
    BluetoothRequestProxyImpl(const BluezQt::Request<> &request) : m_request(request) {}

    void accept(const QVariant &) const override { m_request.accept(); }
    void reject() const override { m_request.reject(); }
    void cancel() const override { m_request.cancel(); }

private:
    BluezQt::Request<> m_request;
};

class BluetoothRequest : public QObject
{
    Q_OBJECT
public:
    enum Type {
        PairingRequest,
        ServiceAuthorizationRequest
    };

    explicit BluetoothRequest(QObject *parent = 0);
    BluetoothRequest(BluetoothRequestProxy *proxy, Type type, const QString &deviceAddress,
                     QObject *parent = 0);
    ~BluetoothRequest();

    Type type() const;
    QString deviceAddress() const;

public slots:
    void accept(const QVariant &replyValue = QVariant());
    void reject();
    void cancel();

private:
    BluetoothRequestProxy *m_proxy;
    QString m_deviceAddress;
    Type m_type;
};

#endif
