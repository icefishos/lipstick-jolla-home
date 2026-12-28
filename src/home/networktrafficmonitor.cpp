// SPDX-License-Identifier: LGPL-2.1-only

#include "networktrafficmonitor.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDebug>
#include <QTimerEvent>

namespace {

template<bool Receive>
[[gnu::noinline, gnu::optimize("no-ipa-sra")]]
bool updateCounter(const QVariantMap &usage, quint64 &last)
{
    const QVariant counter = usage.value(Receive ? QStringLiteral("RX.Bytes") : QStringLiteral("TX.Bytes"));
    if (!counter.isValid())
        return false;

    bool valid = false;
    const quint64 previous = last;
    const quint64 value = counter.toULongLong(&valid);
    if (!valid || value == previous)
        return false;

    last = value;
    return value > previous;
}

QDBusMessage managerCall(const QString &method)
{
    return QDBusMessage::createMethodCall(QStringLiteral("net.connman"), QStringLiteral("/"),
            QStringLiteral("net.connman.Manager"), method);
}

}

ConnmanCounterAdaptor::ConnmanCounterAdaptor(NetworkTrafficMonitor *monitor)
    : QDBusAbstractAdaptor(monitor)
    , m_monitor(monitor)
{
}

ConnmanCounterAdaptor::~ConnmanCounterAdaptor()
{
}

void ConnmanCounterAdaptor::Usage(const QDBusObjectPath &servicePrefix,
                                 const QVariantMap &home, const QVariantMap &roaming)
{
    if (servicePrefix.path().startsWith(m_monitor->m_servicePrefix))
        m_monitor->receiveUsage(home, roaming);
}

void ConnmanCounterAdaptor::Release()
{
    m_monitor->release();
}

NetworkTrafficMonitor::NetworkTrafficMonitor(QObject *parent)
    : QObject(parent)
    , m_adaptor(this)
{
    static unsigned int counter = 0;
    m_path.setPath(QStringLiteral("/NetworkTrafficMonitor_%1_%2")
                   .arg(QCoreApplication::applicationPid()).arg(++counter));
    QDBusConnection::systemBus().registerObject(m_path.path(), this, QDBusConnection::ExportAdaptors);
}

NetworkTrafficMonitor::~NetworkTrafficMonitor()
{
    if (m_polling)
        unregisterCounter();
}

void NetworkTrafficMonitor::classBegin()
{
}

void NetworkTrafficMonitor::componentComplete()
{
    m_complete = true;
    if (m_polling)
        registerCounter();
}

bool NetworkTrafficMonitor::polling() const
{
    return m_polling;
}

void NetworkTrafficMonitor::setPolling(bool polling)
{
    if (m_polling == polling)
        return;

    m_polling = polling;
    if (m_complete) {
        if (polling) {
            registerCounter();
        } else {
            m_downloadTimer.stop();
            m_uploadTimer.stop();
            unregisterCounter();
        }
    }
    emit pollingChanged();
}

int NetworkTrafficMonitor::interval() const
{
    return m_interval;
}

void NetworkTrafficMonitor::setInterval(int interval)
{
    if (m_interval == interval)
        return;

    m_interval = interval;
    if (m_complete && m_polling) {
        unregisterCounter();
        registerCounter();
    }
    emit intervalChanged();
}

int NetworkTrafficMonitor::accuracy() const
{
    return m_accuracy;
}

void NetworkTrafficMonitor::setAccuracy(int accuracy)
{
    if (m_accuracy == accuracy)
        return;

    m_accuracy = accuracy;
    if (m_complete && m_polling) {
        unregisterCounter();
        registerCounter();
    }
    emit accuracyChanged();
}

bool NetworkTrafficMonitor::downloading() const
{
    return m_downloading;
}

bool NetworkTrafficMonitor::uploading() const
{
    return m_uploading;
}

QString NetworkTrafficMonitor::servicePrefix() const
{
    return m_servicePrefix;
}

void NetworkTrafficMonitor::setServicePrefix(const QString &servicePrefix)
{
    if (m_servicePrefix == servicePrefix)
        return;

    m_servicePrefix = servicePrefix;
    emit servicePrefixChanged();
}

void NetworkTrafficMonitor::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_downloadTimer.timerId()) {
        m_downloadTimer.stop();
        m_downloading = false;
        emit downloadingChanged();
    } else if (event->timerId() == m_uploadTimer.timerId()) {
        m_uploadTimer.stop();
        m_uploading = false;
        emit uploadingChanged();
    } else {
        QObject::timerEvent(event);
    }
}

[[gnu::noinline]]
bool NetworkTrafficMonitor::updateDownloadCounters(const QVariantMap &home, const QVariantMap &roaming)
{
    const bool homeChanged = updateCounter<true>(home, m_homeRx);
    return homeChanged | updateCounter<true>(roaming, m_roamingRx);
}

[[gnu::noinline]]
bool NetworkTrafficMonitor::updateUploadCounters(const QVariantMap &home, const QVariantMap &roaming)
{
    // The reference uses the same baselines for RX and TX.
    const bool homeChanged = updateCounter<false>(home, m_homeRx);
    return homeChanged | updateCounter<false>(roaming, m_roamingRx);
}

void NetworkTrafficMonitor::receiveUsage(const QVariantMap &home, const QVariantMap &roaming)
{
    const bool wasDownloading = m_downloading;
    const bool wasUploading = m_uploading;
    if (updateDownloadCounters(home, roaming)) {
        m_downloading = true;
        m_downloadTimer.start(m_interval * 1000 + 100, this);
    } else if (!m_downloadTimer.isActive()) {
        m_downloading = false;
    }

    if (updateUploadCounters(home, roaming)) {
        m_uploading = true;
        m_uploadTimer.start(m_interval * 1000 + 100, this);
    } else if (!m_uploadTimer.isActive()) {
        m_uploading = false;
    }

    if (wasDownloading != m_downloading)
        emit downloadingChanged();
    if (wasUploading != m_uploading)
        emit uploadingChanged();
}

void NetworkTrafficMonitor::release()
{
    if (!m_polling)
        return;

    const bool wasDownloading = m_downloading;
    const bool wasUploading = m_uploading;
    m_polling = false;
    m_downloading = false;
    m_uploading = false;
    m_downloadTimer.stop();
    m_uploadTimer.stop();
    emit pollingChanged();
    if (wasDownloading)
        emit downloadingChanged();
    if (wasUploading)
        emit uploadingChanged();
}

void NetworkTrafficMonitor::registerCounter()
{
    auto request = managerCall(QStringLiteral("RegisterCounter"));
    request.setArguments({QVariant::fromValue(m_path), uint(m_accuracy), uint(m_interval)});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &NetworkTrafficMonitor::registrationFinished);
}

void NetworkTrafficMonitor::unregisterCounter()
{
    auto request = managerCall(QStringLiteral("UnregisterCounter"));
    request.setArguments({QVariant::fromValue(m_path)});
    QDBusConnection::systemBus().asyncCall(request);
}

void NetworkTrafficMonitor::registrationFinished(QDBusPendingCallWatcher *watcher)
{
    watcher->deleteLater();
    const QDBusPendingReply<> reply = *watcher;
    if (reply.isError()) {
        qWarning() << "Failed to register counter" << reply.error().message();
        release();
    }
}
