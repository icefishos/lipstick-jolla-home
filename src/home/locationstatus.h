// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDBusContext>
#include <QHash>
#include <QObject>

class QDBusPendingCallWatcher;
class QDBusServiceWatcher;

class LocationStatus : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString path READ path CONSTANT)
    Q_PROPERTY(State state READ state NOTIFY stateChanged)

public:
    enum State { Off, Acquiring, PartialFix, Fix };
    Q_ENUM(State)

    explicit LocationStatus(QObject *parent = nullptr);
    ~LocationStatus() override = default;

    bool enabled() const;
    bool connected() const;
    QString path() const;
    State state() const;

signals:
    void enabledChanged();
    void connectedChanged();
    void stateChanged();

private slots:
    void positionProviderStatusChanged(qint32 status);
    void serviceUnregistered(const QString &service);
    void providerGetStatusFinished(QDBusPendingCallWatcher *watcher);

private:
    void updateState();

    QDBusServiceWatcher *m_watcher;
    QHash<QString, qint32> m_providerStatus;
    State m_state = Off;
};
