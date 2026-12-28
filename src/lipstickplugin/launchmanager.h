// SPDX-License-Identifier: LGPL-2.1-only

#ifndef LAUNCHMANAGER_H
#define LAUNCHMANAGER_H

#include <MRemoteAction>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDebug>
#include <QFileInfo>
#include <QObject>
#include <QPointer>
#include <QScopedPointer>
#include <QStringList>
#include <QVariant>
#include <QVector>

#include <launcheritem.h>
#include <launchermodel.h>

class LaunchManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(LauncherModel *launcherModel READ launcherModel WRITE setLauncherModel NOTIFY launcherModelChanged)
public:
    explicit LaunchManager(QObject *parent = 0);
    ~LaunchManager();

    LauncherModel *launcherModel() const;
    void setLauncherModel(LauncherModel *model);

    Q_INVOKABLE void launch(LauncherItem *item, const QStringList &arguments);
    Q_INVOKABLE void invokeRemoteAction(const QString &remoteAction, bool trusted);
    Q_INVOKABLE void invokeRemoteTextAction(const QString &remoteAction, const QString &text,
                                            bool trusted);
    Q_INVOKABLE void invokeDBusMethod(const QString &service, const QString &path,
                                      const QString &interface, const QString &method,
                                      const QVariantList &arguments);

signals:
    void launching(LauncherItem *item);
    void launchFailed(LauncherItem *item);
    void launcherModelChanged();

private:
    struct QueuedItem {
        QueuedItem() = default;
        QueuedItem(LauncherItem *item, const QStringList &arguments)
            : item(item)
            , arguments(arguments)
        {
        }
        QueuedItem(LauncherItem *item, const QString &remoteAction, bool keepPrivileges = false,
                   bool showLaunching = true)
            : item(item)
            , remoteAction(remoteAction)
            , keepPrivileges(keepPrivileges)
            , showLaunching(showLaunching)
        {
        }

        QPointer<LauncherItem> item;
        QStringList arguments;
        QString remoteAction;
        bool keepPrivileges = false;
        bool showLaunching = true;
    };

    void launchItem(LauncherItem *item, const QStringList &arguments)
    {
        if (!item->isLaunching()) {
            item->setIsLaunching(true);
            emit launching(item);
        }
        item->launchWithArguments(arguments);
    }

    void launchUnprompted(LauncherItem *item, const QStringList &arguments)
    {
        if (item->dBusActivated()) {
            const MRemoteAction action = item->remoteAction(arguments);
            if (action.isValid()) {
                invokeRemoteAction(action, true);
                return;
            }
        }
        launchItem(item, arguments);
    }

    void invokeRemoteAction(const MRemoteAction &action, bool showLaunching);
    void queuePermissionPrompt(LauncherItem *item, const QStringList &arguments);
    void checkNextPermissions();

    QVector<QueuedItem> m_queue;
    QScopedPointer<QObject> m_unused;
    QPointer<LauncherModel> m_launcherModel;
};

#endif
