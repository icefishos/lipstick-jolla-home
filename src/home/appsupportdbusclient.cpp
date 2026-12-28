#include "appsupportdbusclient.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDebug>
#include <mremoteaction.h>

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

__attribute__((always_inline)) inline QDBusMessage queryIntent(const QString &url, const QString &mimeType)
{
    auto message = QDBusMessage::createMethodCall("com.jolla.apkd", "/com/jolla/apkd",
                                                  "com.jolla.apkd", "queryIntent");
    message.setArguments(QVariantList() << "android.intent.action.VIEW" << url << mimeType
                         << QString() << QString() << QString() << QVariantMap());
    return message;
}

__attribute__((always_inline)) inline void logLauncherError(const QDBusReply<QList<AppInfo>> &reply)
{
    if (!reply.isValid() && !isTransientError(reply.error()))
        qWarning() << "Invalid launcher response" << reply.error().name() << reply.error().message();
}

}

AppSupportLauncherItem::AppSupportLauncherItem(const QString &packageName, const QString &activityName,
                                               const QString &title, const QString &icon, const QString &mimeType)
    : packageName(packageName)
    , activityName(activityName)
    , title(title)
    , icon(icon)
    , mimeType(mimeType)
{
}

QString AppSupportLauncherItem::displayTitle() const
{
    return title;
}

QString AppSupportLauncherItem::iconSource() const
{
    return icon;
}

MRemoteAction AppSupportLauncherItem::launchAction(const QStringList &arguments) const
{
    const QVariantList parameters = QVariantList() << "android.intent.action.VIEW"
            << arguments.first() << mimeType << packageName << activityName << QString() << QVariantMap();
    return MRemoteAction("com.jolla.apkd", "/com/jolla/apkd", "com.jolla.apkd",
                         "launchIntent", parameters, nullptr);
}

AppSupportDBusClient::AppSupportDBusClient(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<AppInfo>();
    qDBusRegisterMetaType<QList<AppInfo>>();
}

void AppSupportDBusClient::resolveLaunchers(const QString &url, const QString &mimeType)
{
    delete m_resolveCall;
    m_resolveCall = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(queryIntent(url, mimeType)), this);
    m_mimeType = mimeType;
    connect(m_resolveCall, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *watcher) {
        const QDBusReply<QList<AppInfo>> reply(*watcher);
        logLauncherError(reply);
        QList<AppSupportLauncherItem> launchers;
        if (reply.isValid()) {
            auto result = reply.value();
            for (AppInfo info : result) {
                launchers.append({info.packageName, info.activityName, info.title,
                                  info.icon, m_mimeType});
            }
        }
        watcher->deleteLater();
        m_resolveCall = nullptr;
        emit launchersResolved(launchers);
    });
}

void AppSupportDBusClient::hasLaunchers(const QString &url, const QString &mimeType, uint requestId)
{
    auto *watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(queryIntent(url, mimeType)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, requestId](QDBusPendingCallWatcher *call) {
        const QDBusReply<QList<AppInfo>> reply(*call);
        logLauncherError(reply);
        const bool available = reply.isValid() && !reply.value().isEmpty();
        call->deleteLater();
        emit hasLaunchersResolved(requestId, available);
    });
}
