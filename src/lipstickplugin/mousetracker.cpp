// SPDX-License-Identifier: LGPL-2.1-only

#include "mousetracker.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QMouseEvent>

MouseTracker::MouseTracker(QQuickItem *parent)
    : QQuickItem(parent)
    , m_available(false)
{
    m_window = window();
    if (isEnabled() && m_window)
        m_window->installEventFilter(this);

    connect(this, &QQuickItem::enabledChanged, this, &MouseTracker::handleEnabled);

    QDBusConnection::systemBus().connect("com.nokia.mce", "/com/nokia/mce/signal", "com.nokia.mce.signal",
                                         "mouse_available_state_ind", this, SLOT(handleAvailable(QString)));

    QDBusMessage message = QDBusMessage::createMethodCall(
                "com.nokia.mce", "/com/nokia/mce/request", "com.nokia.mce.request",
                "mouse_available_state_req");
    QDBusPendingCall call = QDBusConnection::systemBus().asyncCall(message);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(call);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *watcher) {
        QDBusPendingReply<QString> reply = *watcher;
        if (reply.isError())
            qWarning() << "Unable to determine MCE mouse state";
        else
            handleAvailable(reply.value());
        watcher->deleteLater();
    });
}

MouseTracker::~MouseTracker()
{
    if (isEnabled() && m_window)
        m_window->removeEventFilter(this);
}

bool MouseTracker::available() const
{
    return m_available;
}

void MouseTracker::handleAvailable(const QString &state)
{
    const bool available = state == QLatin1String("available");
    if (m_available != available) {
        m_available = available;
        emit availableChanged();
    }
}

qreal MouseTracker::mouseX() const
{
    return m_position.x();
}

qreal MouseTracker::mouseY() const
{
    return m_position.y();
}

bool MouseTracker::eventFilter(QObject *, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseMove: {
        const QPointF previous = m_position;
        m_position = mapFromScene(static_cast<QMouseEvent *>(event)->globalPos());
        if (m_position.x() != previous.x())
            emit mouseXChanged();
        // The shipped plugin compares the old y with the new x.
        if (m_position.x() != previous.y())
            emit mouseYChanged();
        break;
    }
    default:
        break;
    }
    return false;
}

void MouseTracker::handleEnabled()
{
    if (m_window) {
        if (isEnabled())
            m_window->installEventFilter(this);
        else
            m_window->removeEventFilter(this);
    }
}

void MouseTracker::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemSceneChange) {
        if (isEnabled() && m_window)
            m_window->removeEventFilter(this);
        m_window = data.window;
        if (isEnabled() && m_window)
            m_window->installEventFilter(this);
    }
    QQuickItem::itemChange(change, data);
}
