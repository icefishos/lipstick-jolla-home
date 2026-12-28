// SPDX-License-Identifier: LGPL-2.1-only

#ifndef BLUETOOTHOBEXSYSTEMAGENT_H
#define BLUETOOTHOBEXSYSTEMAGENT_H

#include <QDateTime>
#include <QDBusObjectPath>
#include <QHash>
#include <QList>
#include <QVariant>

#include <BluezQt/Device>
#include <BluezQt/InitObexManagerJob>
#include <BluezQt/Manager>
#include <BluezQt/ObexAgent>
#include <BluezQt/ObexManager>
#include <BluezQt/ObexSession>
#include <BluezQt/ObexTransfer>
#include <BluezQt/PendingCall>
#include <BluezQt/Request>

class BluetoothObexSystemAgent : public BluezQt::ObexAgent
{
    Q_OBJECT
public:
    explicit BluetoothObexSystemAgent(QObject *parent = 0);
    ~BluetoothObexSystemAgent();

    QDBusObjectPath objectPath() const override;
    void authorizePush(BluezQt::ObexTransferPtr transfer, BluezQt::ObexSessionPtr session,
                       const BluezQt::Request<QString> &request) override;
    void cancel() override;
    void release() override;

    Q_INVOKABLE void replyToObexAgentRequest(const QString &transferPath, bool acceptFile);
    Q_INVOKABLE void cancelTransfer(const QString &transferPath);
    Q_INVOKABLE void startObexService();

private:
    struct TransferInfo {
        BluezQt::ObexTransferPtr transfer;
        QDBusObjectPath session;
        BluezQt::Request<QString> request;
    };

    void startObexServiceFinished(BluezQt::PendingCall *call);
    void initObexManagerJobResult(BluezQt::InitObexManagerJob *job);
    void obexManagerOperationalChanged(bool operational);
    void registerAgentFinished(BluezQt::PendingCall *call);
    void transferredChanged(quint64 transferred);
    void transferStatusChanged(BluezQt::ObexTransfer::Status status);
    void deviceAdded(BluezQt::DevicePtr device);
    void deviceConnectedChanged(bool connected);

    int findTransfer(const QDBusObjectPath &path);
    void notifyAgentUi(const QByteArray &method, const QVariantList &arguments);

    QList<TransferInfo> m_transfers;
    BluezQt::ManagerPtr m_manager;
    BluezQt::ObexManager *m_obexManager;
    bool m_starting;
    QHash<QString, QDateTime> m_lastTransfers;
};

#endif
