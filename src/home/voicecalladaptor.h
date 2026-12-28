// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDBusAbstractAdaptor>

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
