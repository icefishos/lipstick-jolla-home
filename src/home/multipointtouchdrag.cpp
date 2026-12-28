// SPDX-License-Identifier: LGPL-2.1-only

#include "multipointtouchdrag.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlInfo>
#include <QQuickWindow>
#include <QScreen>
#include <QStyleHints>
#include <QTouchEvent>

MultiPointTouchDrag::MultiPointTouchDrag(QQuickItem *parent)
    : QQuickItem(parent)
    , m_threshold(2 * QGuiApplication::styleHints()->startDragDistance())
{
    connect(this, &QQuickItem::enabledChanged, this, &MultiPointTouchDrag::updateFiltering);
}

MultiPointTouchDrag::~MultiPointTouchDrag()
{
}

int MultiPointTouchDrag::fingers() const
{
    return m_fingers;
}

void MultiPointTouchDrag::setFingers(int fingers)
{
    if (m_fingers == fingers)
        return;

    if (active())
        qmlInfo(this) << "Changing fingers while active -- unspecified behavior";
    m_fingers = fingers;
    emit fingersChanged();
}

MultiPointTouchDrag::Direction MultiPointTouchDrag::direction() const
{
    return m_direction;
}

void MultiPointTouchDrag::setDirection(Direction direction)
{
    if (m_direction == direction)
        return;

    if (active())
        qmlInfo(this) << "Chaning direction while active -- unspecified behavior";
    m_direction = direction;
    emit directionChanged();
}

bool MultiPointTouchDrag::active() const
{
    return m_state == Active;
}

Qt::ScreenOrientation MultiPointTouchDrag::orientation() const
{
    return m_orientation;
}

void MultiPointTouchDrag::setOrientation(Qt::ScreenOrientation orientation)
{
    if (orientation == Qt::PrimaryOrientation && m_window)
        orientation = m_window->screen()->primaryOrientation();
    if (m_orientation == orientation)
        return;

    m_orientation = orientation;
    emit orientationChanged();
}

float MultiPointTouchDrag::delta() const
{
    return m_delta;
}

bool MultiPointTouchDrag::deltaIncreasing() const
{
    return m_deltaIncreasing;
}

void MultiPointTouchDrag::resetDelta()
{
    if (m_delta == 0)
        return;

    m_delta = 0;
    m_deltaIncreasing = false;
    emit deltaChanged();
}

void MultiPointTouchDrag::setDragState(DragState state)
{
    if (m_state == state)
        return;

    const bool wasActive = active();
    if (m_state == Tracking && state == Active) {
        QTouchEvent cancel(QEvent::TouchCancel);
        m_sendingCancel = true;
        QCoreApplication::sendEvent(m_window, &cancel);
        m_sendingCancel = false;
    }
    m_state = state;
    if (wasActive != active())
        emit activeChanged();
}

void MultiPointTouchDrag::updateFiltering()
{
    if (!m_window)
        return;

    const bool enabled = isEnabled();
    if (enabled && !m_filtering) {
        setDragState(Idle);
        resetDelta();
        m_window->installEventFilter(this);
        m_filtering = true;
    } else if (!enabled && m_filtering) {
        m_window->removeEventFilter(this);
        m_filtering = false;
        setDragState(Rejected);
    }
}

void MultiPointTouchDrag::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemSceneChange) {
        if (m_window)
            m_window->removeEventFilter(this);
        m_filtering = false;
        m_window = data.window;
        if (m_window)
            updateFiltering();
    }
    QQuickItem::itemChange(change, data);
}

bool MultiPointTouchDrag::eventFilter(QObject *, QEvent *event)
{
    if (!isEnabled()) {
        setDragState(Rejected);
        return false;
    }

    switch (event->type()) {
    case QEvent::TouchBegin:
        setDragState(Idle);
        resetDelta();
        break;
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
        if (m_state == Idle)
            return false;
        break;
    default:
        return false;
    }
    return !m_sendingCancel && handleTouch(static_cast<QTouchEvent *>(event));
}

bool MultiPointTouchDrag::handleTouch(QTouchEvent *event)
{
    if (event->type() == QEvent::TouchEnd || event->type() == QEvent::TouchCancel) {
        const bool consumed = active() && event->type() == QEvent::TouchEnd;
        setDragState(Idle);
        resetDelta();
        return consumed;
    }

    if (m_state == Rejected)
        return false;

    const auto points = event->touchPoints();
    int fingers = 0;
    float movement = 0;
    float distance = 0;
    const bool landscape = m_orientation == Qt::LandscapeOrientation
            || m_orientation == Qt::InvertedLandscapeOrientation;
    const bool horizontal = (m_direction == Horizontal) != landscape;

    for (const auto &point : points) {
        if (point.state() != Qt::TouchPointReleased)
            ++fingers;
        if (event->type() == QEvent::TouchBegin)
            continue;

        const QPointF step = point.pos() - point.lastPos();
        const QPointF total = point.pos() - point.startPos();
        distance = qMax(distance, float(total.manhattanLength()));
        if (qAbs(step.x()) > qAbs(step.y())) {
            if (horizontal)
                movement += step.x();
        } else if (!horizontal) {
            movement += step.y();
        }
    }

    if (event->type() == QEvent::TouchBegin) {
        setDragState(fingers <= m_fingers ? Tracking : Rejected);
        return false;
    }

    if (m_state == Tracking) {
        if (fingers < m_fingers || (fingers > m_fingers && distance > m_threshold))
            setDragState(Rejected);
        else if (fingers == m_fingers)
            setDragState(Active);
    }

    if (active() && fingers == m_fingers && !points.isEmpty()) {
        if (m_orientation == Qt::InvertedPortraitOrientation
                || m_orientation == Qt::InvertedLandscapeOrientation)
            movement = -movement;
        movement /= points.count();
        if (m_orientation != Qt::PrimaryOrientation && m_window) {
            const QRect geometry = m_window->geometry();
            const int extent = landscape ? geometry.width() : geometry.height();
            if (extent > 0)
                m_delta += movement / extent;
        }
        m_deltaIncreasing = movement > 0;
        emit deltaChanged();
    }
    return active();
}
