// SPDX-License-Identifier: LGPL-2.1-only

#include "lockscreen.h"

#include <QDebug>
#include <QGuiApplication>
#include <QQmlError>
#include <QScreen>
#include <closeeventeater.h>
#include <homewindow.h>
#include <lipstickqmlpath.h>
#include <mdconfitem.h>

LockScreen::LockScreen(QObject *parent)
    : QObject(parent)
    , m_window(new HomeWindow)
{
    m_window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
    m_window->setWindowTitle("Lock Screen");

    const MDConfItem fakeOperator("/desktop/lipstick-jolla-home/fake_operator");
    const QVariant value = fakeOperator.value();
    m_window->setContextProperty("fakeOperator", value.isValid() ? value.toString() : QString(""));
    m_window->setSource(QmlPath::to("lockscreen/LockScreen.qml"));
    if (m_window->hasErrors()) {
        qWarning() << "LockScreen: Errors while loading LockScreen.qml";
        qWarning() << m_window->errors();
    }
    m_window->installEventFilter(new CloseEventEater(this));
    m_window->showFullScreen();
}

LockScreen::~LockScreen() = default;
