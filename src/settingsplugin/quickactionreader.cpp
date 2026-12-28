#include "quickactionreader.h"

#include <QDBusConnection>
#include <QQmlInfo>

#include <MRemoteAction>

namespace {
const QString MethodKey = QStringLiteral("remote-method");
const QString ServiceKey = QStringLiteral("remote-service");
const QString PathKey = QStringLiteral("remote-path");
const QString InterfaceKey = QStringLiteral("remote-interface");
const QString ArgumentsKey = QStringLiteral("remote-arguments");
const QString RequiresPackageKey = QStringLiteral("requires-package");
}

QuickActionReader::QuickActionReader(QObject *parent)
    : QObject(parent)
{
}

QuickActionReader::~QuickActionReader()
{
}

void QuickActionReader::callAction(const QVariantMap &action, const char *errorSlot)
{
    QString method = action.value(MethodKey).toString();
    QDBusMessage call = QDBusMessage::createMethodCall(action.value(ServiceKey).toString(),
                                                       action.value(PathKey).toString(),
                                                       action.value(InterfaceKey).toString(),
                                                       method);
    call.setArguments(action.value(ArgumentsKey).toList());

    if (!QDBusConnection::sessionBus().callWithCallback(call, this, 0, errorSlot)) {
        qmlInfo(this) << qPrintable(QString("Failed to initialize dbus call to: service=%1 path=%2 interface=%3 method=%4. Error was: %5 %6")
                                    .arg(action.value(ServiceKey).toString())
                                    .arg(action.value(PathKey).toString())
                                    .arg(action.value(InterfaceKey).toString())
                                    .arg(method)
                                    .arg(QDBusConnection::sessionBus().lastError().name())
                                    .arg(QDBusConnection::sessionBus().lastError().message()));
    }
}

void QuickActionReader::showInStore(const QString &package)
{
    QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("com.jolla.jollastore"),
                                                       QStringLiteral("/StoreClient"),
                                                       QStringLiteral("com.jolla.jollastore"),
                                                       QStringLiteral("showApp"));
    call.setArguments(QVariantList() << package);
    if (QDBusConnection::sessionBus().call(call, QDBus::NoBlock).type() == QDBusMessage::ErrorMessage)
        qmlInfo(this) << "call to com.jolla.jollastore failed: " << QDBusConnection::sessionBus().lastError();
}

void QuickActionReader::triggerAction(const QVariantMap &action)
{
    if (!m_actions.contains(action))
        m_actions.append(action);
    callAction(action, SLOT(triggerActionError(QDBusError,QDBusMessage)));
}

void QuickActionReader::triggerActionError(QDBusError error, QDBusMessage msg)
{
    // Actions often have no reply.
    if (error.name() == QStringLiteral("org.freedesktop.DBus.Error.NoReply"))
        return;

    qmlInfo(this) << qPrintable(QString("Failed to send dbus call to: service=%1 path=%2 interface=%3 method=%4. Error was: %5 %6")
                                .arg(msg.service())
                                .arg(msg.path())
                                .arg(msg.interface())
                                .arg(msg.member())
                                .arg(error.name())
                                .arg(error.message()));

    if (error.name() == QStringLiteral("org.freedesktop.DBus.Error.ServiceUnknown")) {
        for (const QVariantMap &action : m_actions) {
            if (action.value(ServiceKey).toString() == msg.service()
                    && action.value(PathKey).toString() == msg.path()
                    && action.value(InterfaceKey).toString() == msg.interface()
                    && action.value(MethodKey).toString() == msg.member()) {
                QString package = action.value(RequiresPackageKey).toString();
                if (!package.isEmpty())
                    showInStore(package);
            }
        }
    }
}

QString QuickActionReader::remoteAction(const QVariantMap &action)
{
    MRemoteAction remote(action.value(ServiceKey).toString(),
                         action.value(PathKey).toString(),
                         action.value(InterfaceKey).toString(),
                         action.value(MethodKey).toString(),
                         action.value(ArgumentsKey).toList());
    return remote.toString();
}
