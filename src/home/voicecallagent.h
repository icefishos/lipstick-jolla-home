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

class VoicecallAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.VoiceCallAgent")
    Q_CLASSINFO("D-Bus Introspection",
                "  <interface name=\"org.bluez.VoiceCallAgent\">\n"
                "    <method name=\"Dial\">\n"
                "      <arg direction=\"in\" type=\"s\" name=\"number\"/>\n"
                "    </method>\n"
                "    <method name=\"Release\"/>\n"
                "  </interface>\n")

public:
    explicit VoicecallAdaptor(QObject *parent);
    ~VoicecallAdaptor() override;

public slots:
    void Dial(const QString &number);
    void Release();
};
