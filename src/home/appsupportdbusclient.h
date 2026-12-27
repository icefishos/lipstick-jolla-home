#pragma once

#include <QList>
#include <QObject>
#include <QString>

class QDBusPendingCallWatcher;

struct AppSupportLauncherItem
{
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
