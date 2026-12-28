#include "appsupportdbusclient.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDebug>
#include <QMap>

namespace {

__attribute__((noinline)) bool isTransientError(const QDBusError &error)
{
    switch (error.type()) {
    case QDBusError::ServiceUnknown:
    case QDBusError::NoReply:
    case QDBusError::Timeout:
    case QDBusError::Disconnected:
    case QDBusError::TimedOut:
        return true;
    case QDBusError::Failed:
        return error.message().contains(QLatin1String("Not ready yet."));
    default:
        return false;
    }
}

}

struct AppInfo
{
    QString packageName;
    QString activityName;
    QString title;
    QString applicationLabel;
    QString icon;
};

Q_DECLARE_METATYPE(AppInfo)

// Keep the shared registration call used by the shipped Qt marshallers.
template __attribute__((noinline)) int qRegisterMetaType<AppInfo>(
        const char *, AppInfo *, QtPrivate::MetaTypeDefinedHelper<AppInfo, true>::DefinedType);

QDBusArgument &operator<<(QDBusArgument &argument, const AppInfo &info)
{
    argument.beginStructure();
    argument << info.packageName;
    argument << info.activityName;
    argument << info.title;
    argument << info.applicationLabel;
    argument << info.icon;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, AppInfo &info)
{
    argument.beginStructure();
    argument >> info.packageName;
    argument >> info.activityName;
    argument >> info.title;
    argument >> info.applicationLabel;
    argument >> info.icon;
    argument.endStructure();
    return argument;
}

namespace {

QDBusMessage queryIntent(const QString &url, const QString &mimeType)
{
    auto message = QDBusMessage::createMethodCall("com.jolla.apkd", "/com/jolla/apkd",
                                                  "com.jolla.apkd", "queryIntent");
    message.setArguments({"android.intent.action.VIEW", url, mimeType, QString(), QString(),
                          QString(), QVariant::fromValue(QMap<QString, QString>())});
    return message;
}

QList<AppInfo> launcherReply(const QDBusPendingCall &call)
{
    const QDBusReply<QList<AppInfo>> reply(call);
    if (!reply.isValid()) {
        const auto error = reply.error();
        if (!isTransientError(error))
            qWarning() << "Invalid launcher response" << error.name() << error.message();
    }
    return reply.value();
}

}

AppSupportDBusClient::AppSupportDBusClient(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<AppInfo>();
    qDBusRegisterMetaType<QList<AppInfo>>();
    qDBusRegisterMetaType<QMap<QString, QString>>();
}

void AppSupportDBusClient::resolveLaunchers(const QString &url, const QString &mimeType)
{
    delete m_resolveCall;
    m_resolveCall = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(queryIntent(url, mimeType)), this);
    m_mimeType = mimeType;
    connect(m_resolveCall, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *watcher) {
        const auto result = launcherReply(*watcher);
        QList<AppSupportLauncherItem> launchers;
        for (const AppInfo &info : result) {
            launchers.append({info.packageName, info.activityName, info.title,
                              info.icon, m_mimeType});
        }
        m_resolveCall = nullptr;
        watcher->deleteLater();
        emit launchersResolved(launchers);
    });
}

void AppSupportDBusClient::hasLaunchers(const QString &url, const QString &mimeType, uint requestId)
{
    auto *watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(queryIntent(url, mimeType)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, requestId](QDBusPendingCallWatcher *call) {
        const bool available = !launcherReply(*call).isEmpty();
        call->deleteLater();
        emit hasLaunchersResolved(requestId, available);
    });
}
