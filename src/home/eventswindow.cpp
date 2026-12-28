// SPDX-License-Identifier: LGPL-2.1-only

#include "eventswindow.h"

#include <QDebug>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlError>
#include <QScreen>
#include <QTranslator>
#include <homewindow.h>
#include <lipstickqmlpath.h>

EventsWindow::EventsWindow(QObject *parent)
    : QObject(parent)
    , m_window(new HomeWindow)
{
    m_window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
    m_window->setWindowTitle("Events");
    m_window->setCategory("events");
    m_window->setContextProperty("eventsWindowLoader", this);
    m_window->setSource(QmlPath::to("eventsview/EventsWindow.qml"));
    if (m_window->hasErrors()) {
        qWarning() << "EventsWindow: Errors while loading EventsWindow.qml";
        qWarning() << m_window->errors();
    }
    m_window->showFullScreen();
}

void EventsWindow::loadTranslations(const QString &sourceName)
{
    if (m_loadedTranslations.contains(sourceName))
        return;

    auto *english = new QTranslator;
    QString englishName = QString::fromUtf8("lipstick-jolla-home-");
    englishName.append(sourceName);
    englishName.append(QString::fromUtf8("_eng_en"));
    if (english->load(englishName, "/usr/share/translations"))
        QCoreApplication::installTranslator(english);

    auto *localized = new QTranslator;
    QString localizedName = QString::fromUtf8("lipstick-jolla-home-");
    localizedName.append(sourceName);
    if (localized->load(QLocale(), localizedName, "_", "/usr/share/translations"))
        QCoreApplication::installTranslator(localized);

    m_loadedTranslations.insert(sourceName);
}

void EventsWindow::show()
{
    if (m_window)
        m_window->show();
}

void EventsWindow::close()
{
    if (m_window) {
        m_window->lower();
        m_window->hide();
    }
}

void EventsWindow::lower()
{
    if (m_window)
        m_window->lower();
}

void EventsWindow::raise()
{
    if (m_window) {
        m_window->show();
        m_window->raise();
    }
}
