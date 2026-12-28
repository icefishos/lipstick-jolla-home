// SPDX-License-Identifier: LGPL-2.1-only

#ifndef BLUETOOTHSYSTEMAGENT_H
#define BLUETOOTHSYSTEMAGENT_H

#include <QDBusObjectPath>
#include <QHash>
#include <QStringList>
#include <QVariant>

#include <BluezQt/Adapter>
#include <BluezQt/Agent>
#include <BluezQt/Device>
#include <BluezQt/Manager>
#include <BluezQt/PendingCall>
#include <BluezQt/Request>

#include "bluetoothrequest.h"

class BluetoothSystemAgent : public BluezQt::Agent
{
    Q_OBJECT
    Q_ENUMS(Action)
public:
    enum Action {
        Compare,
        EnterPasskey,
        EnterPin,
        DisplayPasskey,
        DisplayPin,
        Authorize,
        AuthorizeServiceConnection
    };

    explicit BluetoothSystemAgent(QObject *parent = 0);
    ~BluetoothSystemAgent();

    QDBusObjectPath objectPath() const override;
    Capability capability() const override;

    void requestPinCode(BluezQt::DevicePtr device, const BluezQt::Request<QString> &request) override;
    void displayPinCode(BluezQt::DevicePtr device, const QString &pinCode) override;
    void requestPasskey(BluezQt::DevicePtr device, const BluezQt::Request<quint32> &request) override;
    void displayPasskey(BluezQt::DevicePtr device, const QString &passkey,
                        const QString &entered) override;
    void requestConfirmation(BluezQt::DevicePtr device, const QString &passkey,
                             const BluezQt::Request<> &request) override;
    void requestAuthorization(BluezQt::DevicePtr device, const BluezQt::Request<> &request) override;
    void authorizeService(BluezQt::DevicePtr device, const QString &uuid,
                          const BluezQt::Request<> &request) override;
    void cancel() override;
    void release() override;

    Q_INVOKABLE void replyToAgentRequest(int requestId, int error, const QString &passkey);
    Q_INVOKABLE void pairWithDevice(const QString &deviceAddress);
    Q_INVOKABLE void cancelPairWithDevice(const QString &deviceAddress);

    void pairingResultConfirmed(const QString &deviceAddress, bool success);

signals:
    void pairingResultConfirmed();

private:
    void usableAdapterChanged(BluezQt::AdapterPtr adapter);
    void serviceUnregistered();
    void registerAgentFinished(BluezQt::PendingCall *call);
    void requestDefaultAgentFinished(BluezQt::PendingCall *call);
    void initiatedPairingFinished(BluezQt::PendingCall *call);

    void notifyActionError(BluezQt::PendingCall::Error error);
    void notifyPairingAction(Action action, const QString &passkey, const QString &deviceAddress,
                             BluetoothRequest *request);
    void notifyServiceAuthorizationAction(const QString &uuid, const QString &deviceAddress,
                                          BluetoothRequest *request);
    void notifyAgentUi(const QByteArray &method, const QVariantList &arguments);

    template <typename T>
    BluetoothRequest *createRequest(const BluezQt::Request<T> &request, BluetoothRequest::Type type,
                                    const QString &deviceAddress)
    {
        return new BluetoothRequest(new BluetoothRequestProxyImpl<T>(request), type,
                                    deviceAddress, this);
    }

    BluezQt::ManagerPtr m_manager;
    QHash<qint64, BluetoothRequest *> m_requests;
    QStringList m_pairingDevices;
    QStringList m_registeredAdapters;
};

#endif
