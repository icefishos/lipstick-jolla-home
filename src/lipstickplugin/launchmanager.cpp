// SPDX-License-Identifier: LGPL-2.1-only

#include "launchmanager.h"

#include <QDBusMetaType>
#include <QDBusVariant>
#include <QMap>

typedef QMap<QString, QDBusVariant> DBusVariantMap;

static const QString SailjailService = QStringLiteral("org.sailfishos.sailjaild1");
static const QString SailjailPath = QStringLiteral("/org/sailfishos/sailjaild1");
static const QString SailjailInterface = QStringLiteral("org.sailfishos.sailjaild1");
static const QString GetAppInfoMethod = QStringLiteral("GetAppInfo");
static const QString PromptMethod = QStringLiteral("PromptLaunchPermissions");
static const QString ModeKey = QStringLiteral("Mode");
static const QString ModeNone = QStringLiteral("None");
static const int PromptTimeout = 5 * 60 * 1000;

inline void LaunchManager::invokeRemoteAction(const MRemoteAction &action, bool showLaunching)
{
    if (!action.isValid()) {
        return;
    }
    LauncherItem *item = m_launcherModel ? m_launcherModel->itemForService(action.serviceName()) : 0;
    if (item) {
        const QueuedItem queued(item, action.toString(), action.keepPrivileges(), showLaunching);
        m_queue.append(queued);
        if (m_queue.count() == 1) {
            checkNextPermissions();
        }
    } else {
        MRemoteAction(action).trigger();
    }
}

inline void LaunchManager::queuePermissionPrompt(LauncherItem *item, const QStringList &arguments)
{
    for (const QueuedItem &queued : m_queue) {
        if (queued.item == item) {
            return;
        }
    }

    QueuedItem queued;
    if (item->dBusActivated()) {
        const MRemoteAction action = item->remoteAction(arguments);
        if (action.isValid()) {
            queued = QueuedItem(item, action.toString());
        }
    }
    if (queued.remoteAction.isEmpty()) {
        queued = QueuedItem(item, arguments);
    }
    m_queue.append(queued);
    if (m_queue.count() == 1) {
        checkNextPermissions();
    }
}

inline void LaunchManager::checkNextPermissions()
{
    if (m_queue.first().showLaunching && !m_queue.first().item->isLaunching()) {
        m_queue.first().item->setIsLaunching(true);
        emit launching(m_queue.first().item);
    }

    QDBusMessage message = QDBusMessage::createMethodCall(
                SailjailService, SailjailPath, SailjailInterface, PromptMethod);
    message.setArguments({ QVariant::fromValue(
                               QFileInfo(m_queue.first().item->filePath()).completeBaseName()) });
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(
                QDBusConnection::systemBus().asyncCall(message, PromptTimeout), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *watcher) {
        watcher->deleteLater();
        QDBusReply<QStringList> reply = *watcher;
        const QueuedItem queued = m_queue.takeFirst();
        if (queued.item) {
            if (!reply.isValid()) {
                queued.item->setIsLaunching(false);
                emit launchFailed(queued.item);
                qWarning() << "Permission check for" << queued.item->filePath() << "failed. Error:"
                           << reply.error().name() << reply.error().message();
            } else if (!queued.remoteAction.isEmpty()) {
                MRemoteAction action(queued.remoteAction);
                action.setKeepPrivileges(queued.keepPrivileges);
                if (queued.showLaunching && !queued.item->isLaunching()) {
                    queued.item->setIsLaunching(true);
                    emit launching(queued.item);
                }
                action.trigger();
            } else {
                launchItem(queued.item, queued.arguments);
            }
        }
        while (!m_queue.isEmpty()) {
            if (m_queue.first().item) {
                checkNextPermissions();
                return;
            }
            m_queue.removeFirst();
        }
    });
}

LaunchManager::LaunchManager(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<DBusVariantMap>();
}

LaunchManager::~LaunchManager()
{
}

LauncherModel *LaunchManager::launcherModel() const
{
    return m_launcherModel;
}

void LaunchManager::setLauncherModel(LauncherModel *model)
{
    if (m_launcherModel != model) {
        m_launcherModel = model;
        emit launcherModelChanged();
    }
}

void LaunchManager::launch(LauncherItem *item, const QStringList &arguments)
{
    if (!item) {
        return;
    }
    if (item->entryType() == QLatin1String("Link")) {
        launchItem(item, arguments);
        return;
    }
    if (item->isSandboxed()) {
        queuePermissionPrompt(item, arguments);
        return;
    }

    QDBusMessage message = QDBusMessage::createMethodCall(
                SailjailService, SailjailPath, SailjailInterface, GetAppInfoMethod);
    message.setArguments({ QVariant::fromValue(QFileInfo(item->filePath()).completeBaseName()) });

    QPointer<LauncherItem> launcherItem(item);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(
                QDBusConnection::systemBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, launcherItem, arguments](QDBusPendingCallWatcher *watcher) {
        watcher->deleteLater();
        if (!launcherItem) {
            return;
        }
        QDBusReply<DBusVariantMap> reply = *watcher;
        if (reply.isValid()) {
            const QString mode = reply.value().value(ModeKey).variant().toString();
            // "None" goes to the prompt here, as in the shipped plugin.
            if (mode == ModeNone) {
                queuePermissionPrompt(launcherItem, arguments);
            } else {
                launchUnprompted(launcherItem, arguments);
            }
        } else if (reply.error().type() == QDBusError::InvalidArgs) {
            launchUnprompted(launcherItem, arguments);
        } else {
            qWarning() << "Could not fetch app mode for" << launcherItem->filePath()
                       << "from Sailjail. Error:" << reply.error().name() << reply.error().message();
            emit launchFailed(launcherItem);
        }
    });
}

void LaunchManager::invokeRemoteAction(const QString &remoteAction, bool trusted)
{
    MRemoteAction action(remoteAction);
    if (trusted) {
        action.setKeepPrivileges(true);
    }
    invokeRemoteAction(action, true);
}

void LaunchManager::invokeRemoteTextAction(const QString &remoteAction, const QString &text,
                                           bool trusted)
{
    MRemoteAction action(remoteAction);
    QVariantList arguments = action.arguments();
    arguments.append(text);
    action.setArguments(arguments);
    if (trusted) {
        action.setKeepPrivileges(true);
    }
    invokeRemoteAction(action, false);
}

void LaunchManager::invokeDBusMethod(const QString &service, const QString &path,
                                     const QString &interface, const QString &method,
                                     const QVariantList &arguments)
{
    invokeRemoteAction(MRemoteAction(service, path, interface, method, arguments), true);
}

#include "moc_launchmanager.cpp"
