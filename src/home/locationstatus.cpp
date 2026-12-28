// SPDX-License-Identifier: LGPL-2.1-only

#include "locationstatus.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDirIterator>
#include <QSettings>

LocationStatus::LocationStatus(QObject *parent)
    : QObject(parent)
    , m_watcher(new QDBusServiceWatcher(this))
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    m_watcher->setConnection(bus);
    connect(m_watcher, SIGNAL(serviceUnregistered(QString)), this, SLOT(serviceUnregistered(QString)));

    if (bus.interface()) {
        const QStringList services = bus.interface()->registeredServiceNames().value();
        QDirIterator providers(QStringLiteral("/usr/share/geoclue-providers"),
                               QStringList(QStringLiteral("*.provider")), QDir::Files);
        while (providers.hasNext()) {
            QSettings provider(providers.next(), QSettings::IniFormat);
            provider.beginGroup(QStringLiteral("Geoclue Provider"));
            const QString service = provider.value(QStringLiteral("Service")).toString();
            if (!services.contains(service))
                continue;

            const QString providerPath = provider.value(QStringLiteral("Path")).toString();
            m_watcher->addWatchedService(service);
            const auto request = QDBusMessage::createMethodCall(service, providerPath,
                    QStringLiteral("org.freedesktop.Geoclue"), QStringLiteral("GetStatus"));
            auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(request), this);
            connect(watcher, SIGNAL(finished(QDBusPendingCallWatcher*)),
                    this, SLOT(providerGetStatusFinished(QDBusPendingCallWatcher*)));
        }
    }

    bus.connect(QString(), QString(), QStringLiteral("org.freedesktop.Geoclue"),
                QStringLiteral("StatusChanged"), this, SLOT(positionProviderStatusChanged(qint32)));
}

LocationStatus::~LocationStatus()
{
}

bool LocationStatus::enabled() const
{
    return m_state != Off;
}

bool LocationStatus::connected() const
{
    return m_state == Fix;
}

QString LocationStatus::path() const
{
    return QLatin1String("system_settings/connectivity/gps_and_location/enable_location");
}

LocationStatus::State LocationStatus::state() const
{
    return m_state;
}

void LocationStatus::positionProviderStatusChanged(qint32 status)
{
    const QString service = message().service();
    if (!m_watcher->watchedServices().contains(service))
        m_watcher->addWatchedService(service);
    m_providerStatus[service] = status;
    updateState();
}

void LocationStatus::serviceUnregistered(const QString &service)
{
    m_watcher->removeWatchedService(service);
    m_providerStatus.remove(service);
    updateState();
}

void LocationStatus::providerGetStatusFinished(QDBusPendingCallWatcher *watcher)
{
    const QDBusPendingReply<qint32> reply = *watcher;
    const QString service = reply.reply().service();
    if (reply.isError())
        m_providerStatus.remove(service);
    else
        m_providerStatus[service] = reply.value();
    watcher->deleteLater();
    updateState();
}

void LocationStatus::updateState()
{
    State next = Off;
    for (qint32 status : m_providerStatus) {
        if (status == 2) {
            if (next == Off)
                next = Acquiring;
            else if (next == Fix)
                next = PartialFix;
        } else if (status == 3) {
            if (next == Off)
                next = Fix;
            else if (next == Acquiring)
                next = PartialFix;
        }
    }

    if (m_state == next)
        return;

    const bool wasEnabled = enabled();
    const bool wasConnected = connected();
    m_state = next;
    emit stateChanged();
    if (wasEnabled != enabled())
        emit enabledChanged();
    if (wasConnected != connected())
        emit connectedChanged();
}
