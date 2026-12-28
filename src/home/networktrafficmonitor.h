// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QBasicTimer>
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QObject>
#include <QQmlParserStatus>
#include <QVariantMap>

class NetworkTrafficMonitor;
class QDBusPendingCallWatcher;

class ConnmanCounterAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "net.connman.Counter")

public:
    explicit ConnmanCounterAdaptor(NetworkTrafficMonitor *monitor);
    ~ConnmanCounterAdaptor() override;

public slots:
    void Usage(const QDBusObjectPath &servicePrefix, const QVariantMap &home, const QVariantMap &roaming);
    void Release();

private:
    NetworkTrafficMonitor *m_monitor;
};

class NetworkTrafficMonitor : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(bool polling READ polling WRITE setPolling NOTIFY pollingChanged)
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY intervalChanged)
    Q_PROPERTY(int accuracy READ accuracy WRITE setAccuracy NOTIFY accuracyChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadingChanged)
    Q_PROPERTY(bool uploading READ uploading NOTIFY uploadingChanged)
    Q_PROPERTY(QString servicePrefix READ servicePrefix WRITE setServicePrefix NOTIFY servicePrefixChanged)

public:
    explicit NetworkTrafficMonitor(QObject *parent = nullptr);
    ~NetworkTrafficMonitor() override;

    void classBegin() override;
    void componentComplete() override;

    bool polling() const;
    void setPolling(bool polling);
    int interval() const;
    void setInterval(int interval);
    int accuracy() const;
    void setAccuracy(int accuracy);
    bool downloading() const;
    bool uploading() const;
    QString servicePrefix() const;
    void setServicePrefix(const QString &servicePrefix);

signals:
    void pollingChanged();
    void intervalChanged();
    void accuracyChanged();
    void downloadingChanged();
    void uploadingChanged();
    void servicePrefixChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    friend class ConnmanCounterAdaptor;
    bool updateDownloadCounters(const QVariantMap &home, const QVariantMap &roaming);
    bool updateUploadCounters(const QVariantMap &home, const QVariantMap &roaming);
    void receiveUsage(const QVariantMap &home, const QVariantMap &roaming);
    void release();
    void registerCounter();
    void unregisterCounter();
    void registrationFinished(QDBusPendingCallWatcher *watcher);

    quint64 m_homeRx = 0;
    quint64 m_homeTx = 0;
    quint64 m_roamingRx = 0;
    quint64 m_roamingTx = 0;
    ConnmanCounterAdaptor m_adaptor;
    QBasicTimer m_uploadTimer;
    QBasicTimer m_downloadTimer;
    QDBusObjectPath m_path;
    QString m_servicePrefix;
    int m_interval = 2;
    int m_accuracy = 10;
    bool m_complete = false;
    bool m_polling = false;
    bool m_downloading = false;
    bool m_uploading = false;
};
