// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusAbstractInterface>
#include <QDBusContext>
#include <QDBusPendingReply>

class VoiceCallInterface : public QDBusAbstractInterface
{
    Q_OBJECT

public:
    VoiceCallInterface(const QString &service, const QString &path,
                       const QDBusConnection &connection, QObject *parent = nullptr);
    ~VoiceCallInterface() override;

public slots:
    QDBusPendingReply<> RegisterAgent(const QDBusObjectPath &agent)
    {
        QList<QVariant> arguments;
        arguments << QVariant::fromValue(agent);
        return asyncCallWithArgumentList(QLatin1String("RegisterAgent"), arguments);
    }

    QDBusPendingReply<> UnregisterAgent(const QDBusObjectPath &agent)
    {
        QList<QVariant> arguments;
        arguments << QVariant::fromValue(agent);
        return asyncCallWithArgumentList(QLatin1String("UnregisterAgent"), arguments);
    }
};

class VoicecallAgent : public QObject, protected QDBusContext
{
    Q_OBJECT

public:
    explicit VoicecallAgent(QObject *parent = nullptr);
    ~VoicecallAgent() override;

signals:
    void dialNumber(const QString &number);

public slots:
    void Dial(const QString &number);

private slots:
    void bluezRegistered();

private:
    VoiceCallInterface *m_interface;
};
