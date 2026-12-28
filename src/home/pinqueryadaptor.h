// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDBusAbstractAdaptor>

class PinQueryAgent;

class PinQueryAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.jolla.PinQuery")
    Q_CLASSINFO("D-Bus Introspection", ""
        "  <interface name=\"com.jolla.PinQuery\">\n"
        "    <method name=\"requestSimPin\"/>\n"
        "    <method name=\"requestSimPin\">\n"
        "      <arg direction=\"in\" type=\"s\" name=\"modemPath\"/>\n"
        "    </method>\n"
        "    <signal name=\"requestCanceled\">\n"
        "      <arg direction=\"out\" type=\"s\" name=\"modemPath\"/>\n"
        "    </signal>\n"
        "  </interface>\n")

public:
    explicit PinQueryAdaptor(PinQueryAgent *agent);

public slots:
    void requestSimPin(const QString &modemPath);
    void requestSimPin();

signals:
    void requestCanceled(const QString &modemPath);
};
