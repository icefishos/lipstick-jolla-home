// SPDX-License-Identifier: LGPL-2.1-only

#include "bluetoothsystemagent.h"

#include <MDConfItem>
#include <QDateTime>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <QTimer>
#include <deviceinfo.h>

#include "bluetoothstatus.h"

class BluetoothNameInitializer : public QObject
{
    Q_OBJECT
public:
    BluetoothNameInitializer(BluezQt::Manager *manager, QObject *parent);
    ~BluetoothNameInitializer();

private:
    void usableAdapterChanged(BluezQt::AdapterPtr adapter);

    MDConfItem m_nameSet;
};

class BluetoothPairingConfirmationWatcher : public QObject
{
    Q_OBJECT
public:
    BluetoothPairingConfirmationWatcher(BluezQt::DevicePtr device, BluetoothSystemAgent *agent,
                                        int timeout);

    QString deviceAdress() const;

private slots:
    void pairedChanged(bool paired);
    void connectedChanged(bool connected);
    void timeout();

private:
    void complete(bool success);

    BluezQt::DevicePtr m_device;
    BluetoothSystemAgent *m_agent;
    QTimer *m_timer;
    bool m_completed;
};

BluetoothPairingConfirmationWatcher::BluetoothPairingConfirmationWatcher(
        BluezQt::DevicePtr device, BluetoothSystemAgent *agent, int timeout)
    : QObject(agent)
    , m_device(device)
    , m_agent(agent)
    , m_timer(new QTimer(this))
    , m_completed(false)
{
    connect(m_device.data(), &BluezQt::Device::pairedChanged,
            this, &BluetoothPairingConfirmationWatcher::pairedChanged);
    connect(m_device.data(), &BluezQt::Device::connectedChanged,
            this, &BluetoothPairingConfirmationWatcher::connectedChanged);

    m_timer->setInterval(timeout);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &BluetoothPairingConfirmationWatcher::timeout);
    m_timer->start();
}

QString BluetoothPairingConfirmationWatcher::deviceAdress() const
{
    return m_device->address();
}

void BluetoothPairingConfirmationWatcher::pairedChanged(bool paired)
{
    if (!m_completed && paired) {
        complete(true);
    }
}

void BluetoothPairingConfirmationWatcher::connectedChanged(bool connected)
{
    if (!m_completed && !connected && !m_device->isPaired()) {
        complete(false);
    }
}

void BluetoothPairingConfirmationWatcher::timeout()
{
    if (!m_device->isPaired()) {
        qWarning() << "Didn't get confirmation of result of pairing result for"
                   << m_device->address() << "assume failure";
        complete(false);
    } else {
        complete(true);
    }
}

void BluetoothPairingConfirmationWatcher::complete(bool success)
{
    if (!m_completed) {
        qWarning() << "Bluetooth: Confirmed pairing with" << m_device->address()
                   << (success ? "succeeded" : "failed");
        m_completed = true;
        m_timer->stop();
        m_agent->pairingResultConfirmed(m_device->address(), success);
        deleteLater();
    }
}

BluetoothNameInitializer::BluetoothNameInitializer(BluezQt::Manager *manager, QObject *parent)
    : QObject(parent)
    , m_nameSet("/desktop/lipstick-jolla-home/default_bluetooth_name_set")
{
    if (!m_nameSet.value().toBool()) {
        connect(manager, &BluezQt::Manager::usableAdapterChanged,
                this, &BluetoothNameInitializer::usableAdapterChanged);
    } else {
        deleteLater();
    }
}

BluetoothNameInitializer::~BluetoothNameInitializer()
{
}

void BluetoothNameInitializer::usableAdapterChanged(BluezQt::AdapterPtr adapter)
{
    if (adapter && adapter->name().isEmpty() && !m_nameSet.value().toBool()) {
        adapter->setName(DeviceInfo().prettyName());
        m_nameSet.set(true);
        m_nameSet.sync();
        deleteLater();
    }
}

void BluetoothSystemAgent::release()
{
    qDebug() << "BlueZ agent: Release()";
    if (m_manager->usableAdapter()) {
        m_registeredAdapters.removeOne(m_manager->usableAdapter()->ubi());
    }
}

BluetoothSystemAgent::BluetoothSystemAgent(QObject *parent)
    : BluezQt::Agent(parent)
    , m_manager(BluetoothStatus::defaultManager())
{
    new BluetoothNameInitializer(m_manager.data(), this);

    connect(m_manager.data(), &BluezQt::Manager::usableAdapterChanged,
            this, &BluetoothSystemAgent::usableAdapterChanged);

    QDBusServiceWatcher *watcher = new QDBusServiceWatcher(
                QStringLiteral("org.bluez"), QDBusConnection::systemBus(),
                QDBusServiceWatcher::WatchForUnregistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered,
            this, &BluetoothSystemAgent::serviceUnregistered);
}

BluetoothSystemAgent::~BluetoothSystemAgent()
{
    qDebug() << "Destroyed Bluetooth system agent";
}

QDBusObjectPath BluetoothSystemAgent::objectPath() const
{
    return QDBusObjectPath(QLatin1String("/com/jolla/bluetooth_system_agent"));
}

BluezQt::Agent::Capability BluetoothSystemAgent::capability() const
{
    return KeyboardDisplay;
}

void BluetoothSystemAgent::usableAdapterChanged(BluezQt::AdapterPtr adapter)
{
    if (adapter) {
        const int index = m_registeredAdapters.indexOf(adapter->ubi());
        if (index < 0) {
            connect(m_manager->registerAgent(this), &BluezQt::PendingCall::finished,
                    this, &BluetoothSystemAgent::registerAgentFinished);
        }
    }
}

void BluetoothSystemAgent::serviceUnregistered()
{
    qDebug() << "BlueZ service was unregistered";
    m_registeredAdapters.clear();
}

void BluetoothSystemAgent::registerAgentFinished(BluezQt::PendingCall *call)
{
    if (call->error()) {
        qWarning() << "registerAgent() call failed:" << call->errorText();
        return;
    }
    qDebug() << "Registered Bluetooth agent:" << objectPath().path();

    if (m_manager->usableAdapter()) {
        m_registeredAdapters.append(m_manager->usableAdapter()->ubi());
        connect(m_manager->requestDefaultAgent(this), &BluezQt::PendingCall::finished,
                this, &BluetoothSystemAgent::requestDefaultAgentFinished);
    }
}

void BluetoothSystemAgent::requestDefaultAgentFinished(BluezQt::PendingCall *call)
{
    if (call->error()) {
        qWarning() << "requestDefaultAgent() call failed:" << call->errorText();
        return;
    }
    qDebug() << "Bluetooth agent now set as default:" << objectPath().path();
}

void BluetoothSystemAgent::pairWithDevice(const QString &deviceAddress)
{
    BluezQt::DevicePtr device = m_manager->deviceForAddress(deviceAddress);
    BluezQt::PendingCall *call = device ? device->pair() : m_manager->pairWithDevice(deviceAddress);
    m_pairingDevices.append(deviceAddress);
    call->setUserData(deviceAddress);
    connect(call, &BluezQt::PendingCall::finished,
            this, &BluetoothSystemAgent::initiatedPairingFinished);

    QVariantList arguments;
    arguments << deviceAddress << (device ? device->name() : deviceAddress);
    notifyAgentUi("initiatedPairingRequest", arguments);
}

void BluetoothSystemAgent::cancelPairWithDevice(const QString &deviceAddress)
{
    if (!m_pairingDevices.contains(deviceAddress)) {
        qWarning() << "No record of initiated pairing to" << deviceAddress;
        return;
    }
    BluezQt::DevicePtr device = m_manager->deviceForAddress(deviceAddress);
    if (device && !device->cancelPairing()->error()) {
        return;
    }
    qWarning() << "Unable to cancel pairing to" << deviceAddress;
}

void BluetoothSystemAgent::initiatedPairingFinished(BluezQt::PendingCall *call)
{
    const QString deviceAddress = call->userData().toString();
    if (m_pairingDevices.contains(deviceAddress)) {
        m_pairingDevices.removeAll(deviceAddress);
        notifyActionError(BluezQt::PendingCall::Error(call->error()));
    }
    if (!call->error()) {
        BluezQt::DevicePtr device = m_manager->deviceForAddress(deviceAddress);
        if (device) {
            device->connectToDevice();
        }
    }
}

void BluetoothSystemAgent::pairingResultConfirmed(const QString &deviceAddress, bool success)
{
    if (m_pairingDevices.contains(deviceAddress)) {
        m_pairingDevices.removeAll(deviceAddress);
        notifyActionError(success ? BluezQt::PendingCall::NoError : BluezQt::PendingCall::UnknownError);
    } else if (!success) {
        notifyActionError(BluezQt::PendingCall::UnknownError);
    } else {
        notifyActionError(BluezQt::PendingCall::NoError);
    }
}

void BluetoothSystemAgent::replyToAgentRequest(int requestId, int error, const QString &passkey)
{
    for (auto it = m_requests.begin(); it != m_requests.end(); ++it) {
        if (it.key() == requestId) {
            BluetoothRequest *request = it.value();
            switch (error) {
            case BluezQt::PendingCall::NoError:
                request->accept(passkey);

                if (request->type() == BluetoothRequest::PairingRequest) {
                    BluezQt::DevicePtr device = m_manager->deviceForAddress(request->deviceAddress());
                    if (!device) {
                        qWarning() << "Unable to find device for" << request->deviceAddress();
                    } else if (!device->isPaired()) {
                        new BluetoothPairingConfirmationWatcher(device, this, 60000);
                    } else {
                        new BluetoothPairingConfirmationWatcher(device, this, 10000);
                    }
                }
                break;
            case BluezQt::PendingCall::Canceled:
            case BluezQt::PendingCall::AuthenticationCanceled:
                request->cancel();
                break;
            default:
                request->reject();
                break;
            }
            request->deleteLater();
            m_requests.erase(it);
            return;
        }
    }
    qWarning() << "Unable to find Bluetooth request" << requestId;
}

void BluetoothSystemAgent::requestPinCode(BluezQt::DevicePtr device,
                                          const BluezQt::Request<QString> &request)
{
    qDebug() << "BlueZ agent: RequestPinCode()" << device->address() << device->name();
    notifyPairingAction(EnterPin, QString(), device->address(),
                        createRequest(request, BluetoothRequest::PairingRequest, device->address()));
}

void BluetoothSystemAgent::displayPinCode(BluezQt::DevicePtr device, const QString &pinCode)
{
    qDebug() << "BlueZ agent: DisplayPinCode()" << device->address() << device->name() << pinCode;
    notifyPairingAction(DisplayPin, pinCode, device->address(), 0);
}

void BluetoothSystemAgent::requestPasskey(BluezQt::DevicePtr device,
                                          const BluezQt::Request<quint32> &request)
{
    qDebug() << "BlueZ agent: RequestPasskey()" << device->address() << device->name();
    notifyPairingAction(EnterPasskey, QString(), device->address(),
                        createRequest(request, BluetoothRequest::PairingRequest, device->address()));
}

void BluetoothSystemAgent::displayPasskey(BluezQt::DevicePtr device, const QString &passkey,
                                          const QString &entered)
{
    qDebug() << "BlueZ agent: DisplayPasskey()" << device->address() << device->name()
             << passkey << entered;
    notifyPairingAction(DisplayPasskey, passkey, device->address(), 0);
}

void BluetoothSystemAgent::requestConfirmation(BluezQt::DevicePtr device, const QString &passkey,
                                               const BluezQt::Request<> &request)
{
    qDebug() << "BlueZ agent: RequestConfirmation()" << device->address() << device->name() << passkey;
    notifyPairingAction(Compare, passkey, device->address(),
                        createRequest(request, BluetoothRequest::PairingRequest, device->address()));
}

void BluetoothSystemAgent::requestAuthorization(BluezQt::DevicePtr device,
                                                const BluezQt::Request<> &request)
{
    qDebug() << "BlueZ agent: RequestAuthorization()" << device->address() << device->name();
    notifyPairingAction(Authorize, QString(), device->address(),
                        createRequest(request, BluetoothRequest::PairingRequest, device->address()));
}

void BluetoothSystemAgent::authorizeService(BluezQt::DevicePtr device, const QString &uuid,
                                            const BluezQt::Request<> &request)
{
    qDebug() << "BlueZ agent: AuthorizeService()" << device->address() << device->name() << uuid;
    notifyServiceAuthorizationAction(uuid, device->address(),
                                     createRequest(request, BluetoothRequest::ServiceAuthorizationRequest,
                                                   device->address()));
}

void BluetoothSystemAgent::cancel()
{
    qDebug() << "BlueZ agent: Cancel()";
    notifyActionError(BluezQt::PendingCall::AuthenticationCanceled);
}

void BluetoothSystemAgent::notifyActionError(BluezQt::PendingCall::Error error)
{
    QVariantList arguments;
    arguments << int(error);
    notifyAgentUi("finishAction", arguments);
    qDebug() << "Pairing finished with error:" << error;
}

void BluetoothSystemAgent::notifyPairingAction(Action action, const QString &passkey,
                                               const QString &deviceAddress, BluetoothRequest *request)
{
    BluezQt::DevicePtr device = m_manager->deviceForAddress(deviceAddress);
    if (!device) {
        qWarning() << "Cannot find device for address" << deviceAddress;
        if (request) {
            request->reject();
            request->deleteLater();
        }
        return;
    }

    QVariantList arguments;
    arguments << deviceAddress << device->name() << int(action) << passkey;
    if (!request) {
        arguments << -1;
    } else {
        const int requestId = QDateTime::currentDateTimeUtc().toTime_t();
        m_requests.insert(requestId, request);
        arguments << requestId;
    }
    notifyAgentUi("agentPairingAction", arguments);
}

void BluetoothSystemAgent::notifyServiceAuthorizationAction(const QString &uuid,
                                                            const QString &deviceAddress,
                                                            BluetoothRequest *request)
{
    if (!request) {
        qWarning() << "Error: no request provided for service authorization request";
        return;
    }
    const int requestId = QDateTime::currentDateTimeUtc().toTime_t();
    m_requests.insert(requestId, request);

    QVariantList arguments;
    BluezQt::DevicePtr device = m_manager->deviceForAddress(deviceAddress);
    arguments << deviceAddress << (device ? device->name() : QString()) << uuid << requestId;
    notifyAgentUi("agentServiceAuthorizationAction", arguments);
}

void BluetoothSystemAgent::notifyAgentUi(const QByteArray &method, const QVariantList &arguments)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
                QLatin1String("com.jolla.Bluetooth"), QLatin1String("/agent_ui"),
                QLatin1String("com.jolla.Bluetooth"), method);
    message.setArguments(arguments);
    QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
}

#include "bluetoothsystemagent.moc"
