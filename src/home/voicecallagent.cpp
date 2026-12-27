#include "voicecallagent.h"

#include <QDBusConnectionInterface>
#include <QDBusServiceWatcher>
#include <QDebug>

namespace {

const char agentPath[] = "/com/jolla/Voicecall";

}

VoicecallAgent::VoicecallAgent(QObject *parent)
    : QObject(parent)
    , m_interface(nullptr)
{
    new VoicecallAdaptor(this);
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.registerObject(agentPath, this, QDBusConnection::ExportAdaptors)) {
        qWarning("Can't register /com/jolla/Voicecall object for the D-Bus service.");
        return;
    }

    auto *watcher = new QDBusServiceWatcher("org.bluez", QDBusConnection::systemBus(),
                                           QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher, SIGNAL(serviceRegistered(QString)), this, SLOT(bluezRegistered()));
    if (QDBusConnection::systemBus().interface()->isServiceRegistered("org.bluez")) {
        bluezRegistered();
    } else {
        qDebug() << "VoiceCall service is not registered";
    }
}

VoicecallAgent::~VoicecallAgent() = default;

void VoicecallAgent::Dial(const QString &number)
{
    qDebug() << "Voicecall agent dialing";
    emit dialNumber(number);
}

void VoicecallAgent::bluezRegistered()
{
    delete m_interface;
    m_interface = new VoiceCallInterface("org.bluez", "/", QDBusConnection::systemBus(), this);
    const QDBusPendingReply<> reply = m_interface->RegisterAgent(QDBusObjectPath(QLatin1String(agentPath)));
    if (reply.isError()) {
        qWarning() << "VoiceCallAgent: cannot register VOICECALL AGENT at path" << "/com/jolla/Voicecall";
    } else {
        qDebug() << "Registered VoiceCallAgent" << "/com/jolla/Voicecall";
    }
}

VoicecallAdaptor::VoicecallAdaptor(QObject *parent)
    : QDBusAbstractAdaptor(parent)
{
    setAutoRelaySignals(true);
}

VoicecallAdaptor::~VoicecallAdaptor() = default;

void VoicecallAdaptor::Dial(const QString &number)
{
    QMetaObject::invokeMethod(parent(), "Dial", Q_ARG(QString, number));
}

void VoicecallAdaptor::Release()
{
    QMetaObject::invokeMethod(parent(), "Release");
}

VoiceCallInterface::VoiceCallInterface(const QString &service, const QString &path,
                                       const QDBusConnection &connection, QObject *parent)
    : QDBusAbstractInterface(service, path, "org.bluez.VoiceCall", connection, parent)
{
}

VoiceCallInterface::~VoiceCallInterface() = default;
