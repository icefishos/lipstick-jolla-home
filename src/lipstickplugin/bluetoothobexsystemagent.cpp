// SPDX-License-Identifier: LGPL-2.1-only

#include "bluetoothobexsystemagent.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>

#include "bluetoothstatus.h"

BluetoothObexSystemAgent::BluetoothObexSystemAgent(QObject *parent)
    : BluezQt::ObexAgent(parent)
    , m_manager(BluetoothStatus::defaultManager())
    , m_obexManager(0)
    , m_starting(false)
{
    m_obexManager = new BluezQt::ObexManager(this);
    connect(m_obexManager, &BluezQt::ObexManager::operationalChanged,
            this, &BluetoothObexSystemAgent::obexManagerOperationalChanged);
    connect(m_manager.data(), &BluezQt::Manager::deviceAdded,
            this, &BluetoothObexSystemAgent::deviceAdded);
}

BluetoothObexSystemAgent::~BluetoothObexSystemAgent()
{
}

QDBusObjectPath BluetoothObexSystemAgent::objectPath() const
{
    return QDBusObjectPath(QLatin1String("/com/jolla/obexservice/agent"));
}

void BluetoothObexSystemAgent::startObexServiceFinished(BluezQt::PendingCall *call)
{
    if (call->error()) {
        qWarning() << "BluezQt::ObexManager::startService() failed:" << call->errorText();
        m_starting = false;
        return;
    }
    BluezQt::InitObexManagerJob *job = m_obexManager->init();
    job->start();
    connect(job, &BluezQt::InitObexManagerJob::result,
            this, &BluetoothObexSystemAgent::initObexManagerJobResult);
}

void BluetoothObexSystemAgent::initObexManagerJobResult(BluezQt::InitObexManagerJob *job)
{
    if (job->error()) {
        qWarning() << "Error initializing OBEX Manager:" << job->errorText();
    }
}

void BluetoothObexSystemAgent::obexManagerOperationalChanged(bool operational)
{
    if (operational) {
        connect(m_obexManager->registerAgent(this), &BluezQt::PendingCall::finished,
                this, &BluetoothObexSystemAgent::registerAgentFinished);
    }
}

void BluetoothObexSystemAgent::registerAgentFinished(BluezQt::PendingCall *call)
{
    if (call->error()) {
        qWarning() << "BluezQt::ObexManager::registerAgent() failed:" << call->errorText();
        return;
    }
    qDebug() << "Registered Bluetooth OBEX agent:" << objectPath().path();
}

void BluetoothObexSystemAgent::release()
{
    qDebug() << "BluetoothObexSystemAgent: agent released";
}

void BluetoothObexSystemAgent::notifyAgentUi(const QByteArray &method, const QVariantList &arguments)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
                QLatin1String("com.jolla.obex"), QLatin1String("/agent_ui"),
                QLatin1String("com.jolla.obex"), method);
    message.setArguments(arguments);
    QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
}

void BluetoothObexSystemAgent::startObexService()
{
    if (m_obexManager->isOperational() || m_starting) {
        return;
    }
    m_starting = true;
    connect(BluezQt::ObexManager::startService(), &BluezQt::PendingCall::finished,
            this, &BluetoothObexSystemAgent::startObexServiceFinished);
}

void BluetoothObexSystemAgent::replyToObexAgentRequest(const QString &transferPath, bool acceptFile)
{
    const int index = findTransfer(QDBusObjectPath(transferPath));
    if (index < 0) {
        qWarning() << "Cannot reply to OBEX request, no matching transfer found for:" << transferPath;
        return;
    }

    TransferInfo &info = m_transfers[index];
    if (acceptFile) {
        qDebug() << "Accepting OBEX incoming file request for" << transferPath;
        info.request.accept(info.transfer->name());
    } else {
        qDebug() << "Rejecting OBEX incoming file request for" << transferPath;
        info.request.reject();
    }
}

void BluetoothObexSystemAgent::cancelTransfer(const QString &transferPath)
{
    const int index = findTransfer(QDBusObjectPath(transferPath));
    if (index < 0) {
        qDebug() << "Cannot cancel OBEX transfer, no matching transfer found for" << transferPath;
        return;
    }
    m_transfers[index].transfer->cancel();
}

int BluetoothObexSystemAgent::findTransfer(const QDBusObjectPath &path)
{
    for (int i = 0; i < m_transfers.count(); ++i) {
        if (m_transfers[i].transfer && m_transfers[i].transfer->objectPath() == path) {
            return i;
        }
    }
    return -1;
}

void BluetoothObexSystemAgent::authorizePush(BluezQt::ObexTransferPtr transfer,
                                             BluezQt::ObexSessionPtr session,
                                             const BluezQt::Request<QString> &request)
{
    qDebug() << "BluetoothObexSystemAgent: received OBEX push request to receive"
             << transfer->name() << "from" << session->destination();

    if (!m_manager) {
        qWarning() << "No Bluetooth manager set, rejecting request!";
        request.reject();
        return;
    }

    BluezQt::DevicePtr device = m_manager->deviceForAddress(session->destination());
    if (!device) {
        qWarning() << "Cannot find device for address:" << session->destination();
        request.reject();
        return;
    }

    bool trusted = device->isTrusted();
    if (!trusted) {
        // Further files from the same session are let through without asking again.
        const QDateTime last = m_lastTransfers.value(device->address());
        trusted = last.isValid()
                && last.secsTo(QDateTime::currentDateTime().toTimeSpec(Qt::UTC)) < 10000;
    }

    TransferInfo info = { transfer, session->objectPath(), request };
    m_transfers.append(info);

    connect(transfer.data(), &BluezQt::ObexTransfer::statusChanged,
            this, &BluetoothObexSystemAgent::transferStatusChanged);
    connect(transfer.data(), &BluezQt::ObexTransfer::transferredChanged,
            this, &BluetoothObexSystemAgent::transferredChanged);

    QVariantList arguments;
    arguments << transfer->objectPath().path()
              << session->objectPath().path()
              << transfer->name()
              << transfer->type()
              << int(transfer->size())
              << trusted;
    notifyAgentUi("authorizePush", arguments);
}

void BluetoothObexSystemAgent::cancel()
{
    if (m_transfers.count() > 0) {
        const TransferInfo &info = m_transfers.last();
        if (info.transfer && info.transfer->status() == BluezQt::ObexTransfer::Queued) {
            QVariantList arguments;
            arguments << info.transfer->objectPath().path();
            m_transfers.removeLast();
            qDebug() << "OBEX request canceled:" << arguments.last().toString();
            notifyAgentUi("pendingTransferCanceled", arguments);
        }
    }
}

void BluetoothObexSystemAgent::transferredChanged(quint64 transferred)
{
    BluezQt::ObexTransfer *transfer = qobject_cast<BluezQt::ObexTransfer *>(sender());
    if (transfer->size() != 0) {
        QVariantList arguments;
        arguments << transfer->objectPath().path() << QVariant::fromValue(transferred);
        notifyAgentUi("transferProgressChanged", arguments);
    }
}

void BluetoothObexSystemAgent::transferStatusChanged(BluezQt::ObexTransfer::Status status)
{
    BluezQt::ObexTransfer *transfer = qobject_cast<BluezQt::ObexTransfer *>(sender());

    QVariantList arguments;
    arguments << transfer->objectPath().path() << int(status);
    notifyAgentUi("transferStatusChanged", arguments);

    if (status == BluezQt::ObexTransfer::Complete || status == BluezQt::ObexTransfer::Error) {
        const int index = findTransfer(transfer->objectPath());
        if (index < 0) {
            qWarning() << "Cannot remove completed transfer, no matching transfer found for:"
                       << transfer->objectPath().path();
            return;
        }
        BluezQt::ObexSessionPtr session = m_obexManager->sessionForPath(m_transfers[index].session);
        if (session) {
            m_lastTransfers[session->destination()] = QDateTime::currentDateTime().toTimeSpec(Qt::UTC);
        }
        m_transfers.removeAt(index);
    }
}

void BluetoothObexSystemAgent::deviceAdded(BluezQt::DevicePtr device)
{
    connect(device.data(), &BluezQt::Device::connectedChanged,
            this, &BluetoothObexSystemAgent::deviceConnectedChanged);
}

void BluetoothObexSystemAgent::deviceConnectedChanged(bool connected)
{
    BluezQt::Device *device = qobject_cast<BluezQt::Device *>(sender());
    if (!connected) {
        m_lastTransfers.remove(device->address());
    }
}
