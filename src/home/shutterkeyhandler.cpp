// SPDX-License-Identifier: LGPL-2.1-only

#include "shutterkeyhandler.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <policy/resources.h>

ShutterKeyHandler::ShutterKeyHandler(QObject *parent)
    : QObject(parent)
    , m_resources(new ResourcePolicy::ResourceSet("event"))
{
    m_timer.setInterval(700);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &ShutterKeyHandler::pressAndHold);

    m_resources->setAlwaysReply();
    m_resources->addResourceObject(new ResourcePolicy::SnapButtonResource);
    connect(m_resources, &ResourcePolicy::ResourceSet::resourcesGranted, this, &ShutterKeyHandler::resourceGained);
    connect(m_resources, &ResourcePolicy::ResourceSet::lostResources, this, &ShutterKeyHandler::resourceLost);
    m_resources->acquire();

    QCoreApplication::instance()->installEventFilter(this);
}

ShutterKeyHandler::~ShutterKeyHandler()
{
    delete m_resources;
}

bool ShutterKeyHandler::enabled() const
{
    return m_enabled;
}

void ShutterKeyHandler::setEnabled(bool enabled)
{
    if (m_enabled != enabled) {
        m_enabled = enabled;
        emit enabledChanged();
        m_timer.stop();
    }
}

void ShutterKeyHandler::resourceGained(QList<ResourcePolicy::ResourceType>)
{
    m_resourceGranted = true;
}

void ShutterKeyHandler::resourceLost()
{
    m_resourceGranted = false;
    m_timer.stop();
}

bool ShutterKeyHandler::eventFilter(QObject *, QEvent *event)
{
    if (!m_resourceGranted)
        return false;

    if (event->type() == QEvent::KeyPress) {
        if (static_cast<QKeyEvent *>(event)->key() != Qt::Key_Camera)
            return false;
        if (m_enabled)
            m_timer.start();
        return true;
    }
    if (event->type() == QEvent::KeyRelease) {
        if (static_cast<QKeyEvent *>(event)->key() != Qt::Key_Camera)
            return false;
        m_timer.stop();
        return true;
    }
    return false;
}
