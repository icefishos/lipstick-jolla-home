// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QByteArray>
#include <QDBusAbstractAdaptor>
#include <QString>

class QDBusArgument;

class NfcAgent : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.sailfishos.system_nfc")
    Q_CLASSINFO("D-Bus Introspection",
                "  <interface name=\"org.sailfishos.system_nfc\">\n"
                "    <method name=\"handleNfcTagUri\">\n"
                "      <arg direction=\"in\" type=\"s\" name=\"uri\"/>\n"
                "      <arg direction=\"out\" type=\"i\" name=\"status\"/>\n"
                "    </method>\n"
                "    <method name=\"handleNfcTagText\">\n"
                "      <arg direction=\"in\" type=\"s\" name=\"text\"/>\n"
                "      <arg direction=\"out\" type=\"i\" name=\"status\"/>\n"
                "    </method>\n"
                "    <method name=\"handleNfcTagSmartPoster\">\n"
                "      <arg direction=\"in\" type=\"s\" name=\"uri\"/>\n"
                "      <arg direction=\"in\" type=\"s\" name=\"title\"/>\n"
                "      <arg direction=\"in\" type=\"s\" name=\"type\"/>\n"
                "      <arg direction=\"in\" type=\"u\" name=\"size\"/>\n"
                "      <arg direction=\"in\" type=\"i\" name=\"action\"/>\n"
                "      <arg direction=\"in\" type=\"(say)\" name=\"icon\"/>\n"
                "      <arg direction=\"out\" type=\"i\" name=\"status\"/>\n"
                "    </method>\n"
                "  </interface>\n")

public:
    struct Icon {
        QString type;
        QByteArray data;
    };

    explicit NfcAgent(QObject *parent);
    ~NfcAgent() override;

public slots:
    int handleNfcTagUri(const QString &content);
    int handleNfcTagText(const QString &content);
    int handleNfcTagSmartPoster(const QString &uri, const QString &title, const QString &type,
                                uint size, int action, const NfcAgent::Icon &icon);
    void handleTargetPresentChanged(bool present);

private slots:
    void closeWindow();
    void screenUnlocked();
    void screenTurnedOff();

private:
    struct Private;
    Private *d;
};


QDBusArgument &operator<<(QDBusArgument &argument, const NfcAgent::Icon &icon);
const QDBusArgument &operator>>(const QDBusArgument &argument, NfcAgent::Icon &icon);
