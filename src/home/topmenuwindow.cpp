// SPDX-License-Identifier: LGPL-2.1-only

#include "topmenuwindow.h"

#include <QDBusConnection>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlError>
#include <QQuickItem>
#include <QScreen>
#include <homewindow.h>
#include <lipstickqmlpath.h>

TopMenuWindow::TopMenuWindow(QObject *parent)
    : QObject(parent)
    , m_window(new HomeWindow)
{
    m_window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
    m_window->setWindowTitle("TopMenu");
    m_window->setCategory("topmenu");
    m_window->setSource(QmlPath::to("topmenu/TopMenuWindow.qml"));
    if (m_window->hasErrors()) {
        qWarning() << "TopMenuWindow: Errors while loading TopMenuWindow.qml";
        qWarning() << m_window->errors();
    }

    QDBusConnection::systemBus().connect(QString(), QStringLiteral("/com/nokia/mce/signal"),
                                         QStringLiteral("com.nokia.mce.signal"),
                                         QStringLiteral("power_button_trigger"),
                                         this, SIGNAL(powerButton(QString)));
    m_window->showFullScreen();
}

void TopMenuWindow::powerButton(const QString &button)
{
    if (button == QLatin1String("power-key-menu")) {
        if (QQuickItem *root = m_window->rootObject())
            QMetaObject::invokeMethod(root, "powerButtonTriggered");
    }
}

void TopMenuWindow::show()
{
    if (m_window)
        m_window->show();
}

void TopMenuWindow::close()
{
    if (m_window) {
        m_window->lower();
        m_window->hide();
    }
}

void TopMenuWindow::lower()
{
    if (m_window)
        m_window->lower();
}

void TopMenuWindow::raise()
{
    if (m_window) {
        m_window->show();
        m_window->raise();
    }
}
