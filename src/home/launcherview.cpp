// SPDX-License-Identifier: LGPL-2.1-only

#include "launcherview.h"

#include <QDebug>
#include <QGuiApplication>
#include <QQmlError>
#include <QScreen>
#include <closeeventeater.h>
#include <homewindow.h>
#include <lipstickqmlpath.h>

LauncherView::LauncherView(QObject *parent)
    : QObject(parent)
    , m_window(new HomeWindow)
{
    m_window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
    m_window->setWindowTitle("Launcher");
    m_window->setContextProperty("launcherView", m_window);
    m_window->setSource(QmlPath::to("launcher/LauncherView.qml"));
    if (m_window->hasErrors()) {
        qWarning() << "LauncherView: Errors while loading LauncherView.qml";
        qWarning() << m_window->errors();
    }
    m_window->installEventFilter(new CloseEventEater(this));
    m_window->showFullScreen();
}

LauncherView::~LauncherView() = default;
