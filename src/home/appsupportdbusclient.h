// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QList>
#include <QObject>
#include <QString>

class MRemoteAction;
class QDBusPendingCallWatcher;

struct AppSupportLauncherItem
{
    AppSupportLauncherItem() = default;
    AppSupportLauncherItem(const QString &packageName, const QString &activityName,
                           const QString &title, const QString &icon, const QString &mimeType);

    QString displayTitle() const;
    QString iconSource() const;
    MRemoteAction launchAction(const QStringList &arguments) const;

    QString packageName;
    QString activityName;
    QString title;
    QString icon;
    QString mimeType;
};

class AppSupportDBusClient : public QObject
{
    Q_OBJECT

public:
    explicit AppSupportDBusClient(QObject *parent = nullptr);

    void resolveLaunchers(const QString &url, const QString &mimeType);
    void hasLaunchers(const QString &url, const QString &mimeType, uint requestId);

signals:
    void launchersResolved(const QList<AppSupportLauncherItem> &launchers);
    void hasLaunchersResolved(uint requestId, bool hasLaunchers);

private:
    QString m_mimeType;
    QDBusPendingCallWatcher *m_resolveCall = nullptr;
};
