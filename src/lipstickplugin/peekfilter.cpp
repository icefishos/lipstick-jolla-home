// SPDX-License-Identifier: LGPL-2.1-only

#include "peekfilter.h"

#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QMetaEnum>
#include <QMouseEvent>
#include <QQmlInfo>
#include <QScreen>
#include <QStyleHints>
#include <QTextStream>
#include <qpa/qwindowsysteminterface.h>

#include <silicatheme.h>

static const bool debugTouch = !QString(QLatin1String(qgetenv("LIPSTICK_COMPOSITOR_TOUCH_DEBUG"))).isEmpty();

static int orientationRotation(Qt::ScreenOrientation orientation)
{
    switch (orientation) {
    case Qt::LandscapeOrientation:
        return 3;
    case Qt::InvertedPortraitOrientation:
        return 2;
    case Qt::InvertedLandscapeOrientation:
        return 1;
    default:
        return 0;
    }
}

static int filterRotation(const PeekFilter *filter)
{
    return orientationRotation(filter->orientation())
            - orientationRotation(QGuiApplication::primaryScreen()->primaryOrientation()) + 4;
}

static inline bool isVertical(int index)
{
    return index == PeekFilter::TopIndex || index == PeekFilter::BottomIndex;
}

static inline qreal defaultAcceptMargin(const PeekFilter *filter, const QWindow *window, int index)
{
    return isVertical((index + filterRotation(filter)) % 4) ? window->width() : window->height();
}

PeekFilter::PeekFilter(QQuickItem *parent)
    : QQuickItem(parent)
    , m_attached(0)
    , m_activeAreas(NoArea)
    , m_windowActiveAreas(NoArea)
    , m_enabledAreas(NoArea)
    , m_orientation(Qt::PortraitOrientation)
    , m_rotation(0)
    , m_rejectMargins{ 0, 0, 0, 0 }
    , m_acceptMargins{ 0, 0, 0, 0 }
    , m_progress(0)
    , m_absoluteProgress(0)
    , m_boundaryWidth(24)
    , m_boundaryHeight(24)
    , m_threshold(135)
    , m_extraGestureThreshold(0)
    , m_explicitAcceptMargins{ false, false, false, false }
    , m_explicitBoundaryWidth(false)
    , m_explicitBoundaryHeight(false)
    , m_explicitThreshold(false)
    , m_explicitOrientation(false)
{
    m_extraGestureTimer.setInterval(400);
    m_extraGestureTimer.setSingleShot(true);
    connect(&m_extraGestureTimer, &QTimer::timeout, this, [this]() {
        if (m_absoluteProgress > m_extraGestureThreshold)
            emit extraGestureThresholdExceededChanged();
    });
}

PeekFilter::~PeekFilter()
{
    if (m_attached)
        m_attached->removeFilter(this);
}

void PeekFilter::setBoundaryWidth(qreal width, bool isExplicit)
{
    m_explicitBoundaryWidth = isExplicit;
    if (m_boundaryWidth != width) {
        m_boundaryWidth = width;
        emit boundaryWidthChanged();
        if (m_attached)
            m_attached->invalidate();
    }
}

void PeekFilter::resetBoundaryWidth()
{
    setBoundaryWidth(m_attached ? m_attached->m_boundaryWidth : m_boundaryWidth, false);
}

qreal PeekFilter::extraGestureThreshold() const
{
    return m_extraGestureThreshold;
}

void PeekFilter::setExtraGestureThreshold(qreal threshold)
{
    if (m_extraGestureThreshold != threshold) {
        m_extraGestureThreshold = threshold;
        emit extraGestureThresholdChanged();
    }
}

int PeekFilter::extraGestureDuration() const
{
    return m_extraGestureTimer.interval();
}

void PeekFilter::setExtraGestureDuration(int duration)
{
    if (m_extraGestureTimer.interval() != duration) {
        m_extraGestureTimer.setInterval(duration);
        emit extraGestureDurationChanged();
    }
}

bool PeekFilter::extraGestureThresholdExceeded() const
{
    return m_absoluteProgress > m_extraGestureThreshold && !m_extraGestureTimer.isActive();
}

void PeekFilter::setBoundaryHeight(qreal height, bool isExplicit)
{
    m_explicitBoundaryHeight = isExplicit;
    if (m_boundaryHeight != height) {
        m_boundaryHeight = height;
        emit boundaryHeightChanged();
        if (m_attached)
            m_attached->invalidate();
    }
}

void PeekFilter::resetBoundaryHeight()
{
    setBoundaryHeight(m_attached ? m_attached->m_boundaryHeight : m_boundaryHeight, false);
}

void PeekFilter::setThreshold(qreal threshold, bool isExplicit)
{
    m_explicitThreshold = isExplicit;
    if (m_threshold != threshold) {
        m_threshold = threshold;
        emit thresholdChanged();
    }
}

void PeekFilter::resetThreshold()
{
    setThreshold(m_attached ? m_attached->m_threshold : m_threshold, false);
}

void PeekFilter::setNotchArea(const QRectF &area)
{
    if (m_notchArea != area) {
        m_notchArea = area;
        if (m_attached)
            m_attached->invalidate();
        emit notchAreaChanged();
    }
}

QRectF PeekFilter::notchArea() const
{
    return m_notchArea;
}

void PeekFilter::resetNotchArea()
{
    setNotchArea(QRectF());
}

void PeekFilter::setAreaEnabled(Area area, bool enabled)
{
    const int previous = m_enabledAreas;
    if (enabled)
        m_enabledAreas |= area;
    else
        m_enabledAreas &= ~area;
    const int changed = previous ^ m_enabledAreas;

    if (changed & Left)
        emit leftEnabledChanged();
    if (changed & Right)
        emit rightEnabledChanged();
    if (changed & Top)
        emit topEnabledChanged();
    if (changed & Bottom)
        emit bottomEnabledChanged();

    if (changed && m_attached)
        m_attached->invalidate();
}

void PeekFilter::setAreaActive(Area area, Area windowArea)
{
    const int previous = m_activeAreas;
    const int changed = previous ^ area;
    m_activeAreas = area;

    if (m_attached) {
        const int windowChanged = m_windowActiveAreas ^ windowArea;
        m_windowActiveAreas = windowArea;

        if (windowChanged & Left)
            emit windowLeftActiveChanged();
        if (windowChanged & Right)
            emit windowRightActiveChanged();
        if (windowChanged & Top)
            emit windowTopActiveChanged();
        if (windowChanged & Bottom)
            emit windowBottomActiveChanged();
    }

    if (changed & Left)
        emit leftActiveChanged();
    if (changed & Right)
        emit rightActiveChanged();
    if (changed & Top)
        emit topActiveChanged();
    if (changed & Bottom)
        emit bottomActiveChanged();

    if (changed)
        emit activeChanged();
}

void PeekFilter::setAcceptMargin(int index, qreal margin, bool isExplicit)
{
    m_explicitAcceptMargins[index] = isExplicit;
    if (m_acceptMargins[index] != margin) {
        m_acceptMargins[index] = margin;
        if (m_attached)
            m_attached->invalidate();

        switch (index) {
        case LeftIndex:
            emit leftAcceptMarginChanged();
            break;
        case TopIndex:
            emit topAcceptMarginChanged();
            break;
        case RightIndex:
            emit rightAcceptMarginChanged();
            break;
        case BottomIndex:
            emit bottomAcceptMarginChanged();
            break;
        }
    }
}

void PeekFilter::setRejectMargin(int index, qreal margin)
{
    if (m_rejectMargins[index] != margin) {
        m_rejectMargins[index] = margin;

        switch (index) {
        case LeftIndex:
            emit leftRejectMarginChanged();
            break;
        case TopIndex:
            emit topRejectMarginChanged();
            break;
        case RightIndex:
            emit rightRejectMarginChanged();
            break;
        case BottomIndex:
            emit bottomRejectMarginChanged();
            break;
        }
    }
}

void PeekFilter::startGesture(Area area, Area windowArea)
{
    m_extraGestureTimer.start();
    setAreaActive(area, windowArea);
    emit gestureStarted();
}

void PeekFilter::updateGesture(qreal delta, qreal offset)
{
    const bool wasExceeded = extraGestureThresholdExceeded();

    m_absoluteProgress = qMax<qreal>(0, delta - offset);
    m_progress = qMin<qreal>(qAbs(m_absoluteProgress / m_threshold), 1);

    if (debugTouch)
        qDebug() << "Update gesture abs:" << m_absoluteProgress << "progress:" << m_progress << "threshold:" << m_threshold;

    if (wasExceeded != extraGestureThresholdExceeded())
        emit extraGestureThresholdExceededChanged();
    emit progressChanged();
}

void PeekFilter::finishGesture()
{
    if (debugTouch)
        qDebug() << "Finish gesture abs:" << m_absoluteProgress << "progress:" << m_progress;

    if (m_progress >= 1)
        emit gestureTriggered();
    else
        emit gestureCanceled();

    const bool exceeded = extraGestureThresholdExceeded();
    if (exceeded)
        emit extraGestureTriggered();

    setAreaActive(NoArea, NoArea);

    if (m_progress != 0) {
        m_progress = 0;
        m_absoluteProgress = 0;
        m_extraGestureTimer.stop();
        emit progressChanged();
        if (exceeded)
            emit extraGestureThresholdExceededChanged();
    }
}

void PeekFilter::cancelGesture()
{
    emit gestureCanceled();
    setAreaActive(NoArea, NoArea);

    if (m_progress != 0) {
        m_progress = 0;
        m_absoluteProgress = 0;
        m_extraGestureTimer.stop();
        emit progressChanged();
    }
}

Qt::ScreenOrientation PeekFilter::orientation() const
{
    return m_orientation;
}

void PeekFilter::resetAcceptMargin(int index)
{
    if (QQuickWindow *window = this->window())
        setAcceptMargin(index, defaultAcceptMargin(this, window, index), false);
    else
        m_explicitAcceptMargins[index] = false;
}

void PeekFilter::setOrientation(Qt::ScreenOrientation orientation, bool isExplicit)
{
    m_explicitOrientation = isExplicit;
    if (m_orientation != orientation) {
        m_orientation = orientation;
        emit orientationChanged();

        if (QQuickWindow *window = this->window()) {
            for (int i = 0; i < 4; ++i) {
                if (!m_explicitAcceptMargins[i])
                    setAcceptMargin(i, defaultAcceptMargin(this, window, i), false);
            }
        }
        if (m_attached)
            m_attached->invalidate();
    }
}

void PeekFilter::resetOrientation()
{
    setOrientation(m_attached ? m_attached->m_orientation : Qt::PortraitOrientation, false);
}

PeekFilterAttached *PeekFilter::qmlAttachedProperties(QObject *object)
{
    QObject *window = qobject_cast<QQuickWindow *>(object);
    if (!window) {
        qmlInfo(object) << "PeekFilter can only be attached to a Window.";
        return 0;
    }
    return new PeekFilterAttached(qobject_cast<QQuickWindow *>(window));
}

void PeekFilter::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemSceneChange) {
        if (m_attached) {
            disconnect(this, &QQuickItem::enabledChanged, m_attached, &PeekFilterAttached::invalidate);
            m_attached->removeFilter(this);
            m_attached = 0;
        }

        if (data.window) {
            m_attached = static_cast<PeekFilterAttached *>(
                        qmlAttachedPropertiesObject<PeekFilter>(data.window, true));
            if (m_attached) {
                m_attached->addFilter(this);
                connect(this, &QQuickItem::enabledChanged, m_attached, &PeekFilterAttached::invalidate);

                if (!m_explicitBoundaryWidth)
                    setBoundaryWidth(m_attached->m_boundaryWidth, false);
                if (!m_explicitBoundaryHeight)
                    setBoundaryHeight(m_attached->m_boundaryHeight, false);
                if (!m_explicitThreshold)
                    setThreshold(m_attached->m_threshold, false);
                if (!m_explicitOrientation)
                    setOrientation(m_attached->m_orientation, false);
            }

            for (int i = 0; i < 4; ++i) {
                if (!m_explicitAcceptMargins[i])
                    setAcceptMargin(i, defaultAcceptMargin(this, data.window, i), false);
            }
        }
    }
    QQuickItem::itemChange(change, data);
}

PeekFilterAttached::PeekFilterAttached(QQuickWindow *window)
    : QObject(window)
    , m_window(window)
    , m_boundaryWidth(24)
    , m_boundaryHeight(24)
    , m_startDragDistance(QGuiApplication::styleHints()->startDragDistance())
    , m_threshold(135)
    , m_offset(0)
    , m_velocityLimit(120 * Silica::Theme::instance()->pixelRatio())
    , m_orientation(Qt::PortraitOrientation)
    , m_enabled(true)
    , m_unused(true)
    , m_replaying(false)
    , m_dirty(false)
    , m_state(Idle)
    , m_areas(0)
    , m_reserved(0)
    , m_touchId(-1)
    , m_activeTouches(0)
    , m_pressDelay(400)
    , m_edge(-1)
    , m_keyboardHeight(0)
    , m_keyboardBoundaryWidth(m_boundaryWidth)
    , m_keyboardBoundaryHeight(m_boundaryHeight)
    , m_explicitKeyboardBoundary(false)
    , m_touchDevice(0)
{
    m_window->installEventFilter(this);

    connect(m_window, &QWindow::widthChanged, this, [this]() {
        invalidate();
        for (PeekFilter *filter : m_filters) {
            for (int i = 0; i < 4; ++i) {
                if (!filter->m_explicitAcceptMargins[i])
                    filter->setAcceptMargin(i, defaultAcceptMargin(filter, m_window, i), false);
            }
        }
    });
    connect(m_window, &QWindow::heightChanged, this, [this]() {
        invalidate();
        for (PeekFilter *filter : m_filters) {
            for (int i = 0; i < 4; ++i) {
                if (!filter->m_explicitAcceptMargins[i])
                    filter->setAcceptMargin(i, defaultAcceptMargin(filter, m_window, i), false);
            }
        }
    });
    connect(QGuiApplication::primaryScreen(), &QScreen::primaryOrientationChanged,
            this, &PeekFilterAttached::onPrimaryOrientationChanged);
}

PeekFilterAttached::~PeekFilterAttached()
{
    qDeleteAll(m_events);
    m_events.clear();

    if (m_touchDevice && QWindowSystemInterface::isTouchDeviceRegistered(m_touchDevice))
        QWindowSystemInterface::unregisterTouchDevice(m_touchDevice);
    delete m_touchDevice;
    m_touchDevice = 0;
}

void PeekFilterAttached::invalidate()
{
    m_dirty = true;
}

void PeekFilterAttached::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    emit enabledChanged();
}

void PeekFilterAttached::setBoundaryWidth(qreal width)
{
    if (m_boundaryWidth == width)
        return;

    m_boundaryWidth = width;
    if (m_state == Active)
        qmlInfo(this) << "Changing gesture boundary width while active -- unspecified behavior";
    invalidate();
    emit boundaryWidthChanged();

    for (PeekFilter *filter : m_filters) {
        if (!filter->m_explicitBoundaryWidth)
            filter->setBoundaryWidth(m_boundaryWidth, false);
    }

    if (!m_explicitKeyboardBoundary && m_keyboardBoundaryWidth != m_boundaryWidth) {
        m_keyboardBoundaryWidth = m_boundaryWidth;
        emit keyboardBoundaryWidthChanged();
    } else if (m_keyboardBoundaryWidth > m_boundaryWidth) {
        qWarning() << "boundaryWidth < keyboardBoundaryWidth is unsupported. keyboardBoundaryWidth will be ignored.";
    }
}

void PeekFilterAttached::setBoundaryHeight(qreal height)
{
    if (m_boundaryHeight == height)
        return;

    m_boundaryHeight = height;
    if (m_state == Active)
        qmlInfo(this) << "Changing gesture boundary height while active -- unspecified behavior";
    invalidate();
    emit boundaryHeightChanged();

    for (PeekFilter *filter : m_filters) {
        if (!filter->m_explicitBoundaryHeight)
            filter->setBoundaryHeight(m_boundaryHeight, false);
    }

    if (!m_explicitKeyboardBoundary && m_keyboardBoundaryHeight != m_boundaryHeight) {
        m_keyboardBoundaryHeight = m_boundaryHeight;
        emit keyboardBoundaryHeightChanged();
    } else if (m_keyboardBoundaryHeight > m_boundaryHeight) {
        qWarning() << "boundaryHeight < keyboardBoundaryHeight is unsupported. keyboardBoundaryHeight will be ignored.";
    }
}

void PeekFilterAttached::setThreshold(qreal threshold)
{
    if (m_threshold == threshold)
        return;

    m_threshold = threshold;
    if (m_state == Active)
        qmlInfo(this) << "Changing gesture threshold while active -- unspecified behavior";
    emit thresholdChanged();

    for (PeekFilter *filter : m_filters) {
        if (!filter->m_explicitThreshold)
            filter->setThreshold(m_threshold, false);
    }
}

void PeekFilterAttached::setOrientation(Qt::ScreenOrientation orientation)
{
    if (m_orientation != orientation) {
        m_orientation = orientation;
        emit orientationChanged();
        invalidate();

        for (PeekFilter *filter : m_filters) {
            if (!filter->m_explicitOrientation)
                filter->setOrientation(m_orientation, false);
        }
    }
}

void PeekFilterAttached::setPressDelay(int delay)
{
    if (delay >= 0 && m_pressDelay != delay) {
        m_pressDelay = delay;
        emit pressDelayChanged();
    }
}

void PeekFilterAttached::setKeyboardHeight(qreal height)
{
    if (m_keyboardHeight != height) {
        m_keyboardHeight = height;
        invalidate();
        emit keyboardHeightChanged();
    }
}

void PeekFilterAttached::setKeyboardBoundaryWidth(qreal width)
{
    if (m_keyboardBoundaryWidth == width)
        return;

    m_explicitKeyboardBoundary = true;
    m_keyboardBoundaryWidth = width;
    invalidate();
    emit keyboardBoundaryWidthChanged();
    if (m_keyboardBoundaryWidth > m_boundaryWidth)
        qWarning() << "keyboardBoundaryWidth > boundaryWidth is unsupported. keyboardBoundaryWidth will be ignored.";
}

void PeekFilterAttached::setKeyboardBoundaryHeight(qreal height)
{
    if (m_keyboardBoundaryHeight == height)
        return;

    m_explicitKeyboardBoundary = true;
    m_keyboardBoundaryHeight = height;
    invalidate();
    emit keyboardBoundaryHeightChanged();
    // The shipped plugin compares with the width here as well.
    if (m_keyboardBoundaryHeight > m_boundaryWidth)
        qWarning() << "keyboardBoundaryHeight > boundaryWidth is unsupported. keyboardBoundaryHeight will be ignored.";
}

void PeekFilterAttached::updateGesture(const QPointF &offset)
{
    const qreal delta = QPointF::dotProduct(offset, m_direction);
    for (PeekFilter *filter : m_activeFilters)
        filter->updateGesture(delta, m_offset);
}

void PeekFilterAttached::addFilter(PeekFilter *filter)
{
    m_filters.append(filter);
    invalidate();
}

void PeekFilterAttached::removeFilter(PeekFilter *filter)
{
    m_filters.removeOne(filter);
    for (int i = 0; i < 4; ++i)
        m_areaFilters[i].removeOne(filter);
    invalidate();
}

static inline QRegion edgeRegion(int area, const QSize &size, qreal boundary, qreal rejectMargin,
                                 qreal acceptMargin)
{
    const qreal length = !(area & (PeekFilter::Left | PeekFilter::Right)) ? size.width() : size.height();
    const qreal reject = qBound<qreal>(0, rejectMargin, length);
    const qreal accept = qBound<qreal>(0, acceptMargin, length - reject);
    const qreal extent = accept - reject;

    switch (area) {
    case PeekFilter::Left:
        return QRegion(QRect(0, reject, boundary, extent))
                .united(QRect(0, size.height() - accept, boundary, extent));
    case PeekFilter::Top:
        return QRegion(QRect(reject, 0, extent, boundary))
                .united(QRect(size.width() - accept, 0, extent, boundary));
    case PeekFilter::Right:
        return QRegion(QRect(size.width() - boundary, reject, boundary, extent))
                .united(QRect(size.width() - boundary, size.height() - accept, boundary, extent));
    case PeekFilter::Bottom:
        return QRegion(QRect(reject, size.height() - boundary, extent, boundary))
                .united(QRect(size.width() - accept, size.height() - boundary, extent, boundary));
    default:
        return QRegion();
    }
}

void PeekFilterAttached::update()
{
    if (!m_dirty)
        return;
    m_dirty = false;

    const QSize size = m_window->size();

    for (int i = 0; i < 4; ++i) {
        const int area = 1 << i;
        m_areaFilters[i].clear();

        for (PeekFilter *filter : m_filters) {
            const int rotation = filterRotation(filter);
            const int index = (rotation + i) % 4;
            filter->m_rotation = rotation % 4;

            const qreal boundary = isVertical(index) ? filter->m_boundaryHeight : filter->m_boundaryWidth;
            QRegion region = edgeRegion(area, size, boundary, filter->m_rejectMargins[index],
                                        filter->m_acceptMargins[index]);
            if (m_orientation == Qt::PortraitOrientation && i == PeekFilter::TopIndex)
                region |= filter->notchArea().toRect();

            filter->m_regions[i] = region;
            const int filterArea = 1 << ((rotation + i) & 3);
            if (filter->isEnabled() && (filterArea & filter->m_enabledAreas))
                m_areaFilters[i].append(filter);
        }
    }

    for (int i = 0; i < 4; ++i) {
        m_regions[i] = QRegion();
        foreach (PeekFilter *filter, m_areaFilters[i])
            m_regions[i] |= filter->m_regions[i];
    }

    const int keyboardWidth = m_keyboardBoundaryWidth;
    const int keyboardExtent = m_keyboardHeight - m_keyboardBoundaryHeight;
    switch (m_orientation) {
    default:
        m_keyboardRect = QRect(keyboardWidth, size.height() - m_keyboardHeight,
                               size.width() - 2.0 * m_keyboardBoundaryWidth, keyboardExtent);
        break;
    case Qt::LandscapeOrientation:
        // The shipped plugin uses the boundary height twice here.
        m_keyboardRect = QRect(m_keyboardBoundaryHeight, keyboardWidth,
                               keyboardExtent, size.height() - 2.0 * m_keyboardBoundaryHeight);
        break;
    case Qt::InvertedPortraitOrientation:
        m_keyboardRect = QRect(keyboardWidth, m_keyboardBoundaryHeight,
                               size.width() - 2.0 * m_keyboardBoundaryWidth, keyboardExtent);
        break;
    case Qt::InvertedLandscapeOrientation:
        m_keyboardRect = QRect(size.width() - m_keyboardHeight, keyboardWidth,
                               keyboardExtent, size.height() - 2.0 * m_keyboardBoundaryWidth);
        break;
    }
}

void PeekFilterAttached::setState(FilterState state)
{
    if (m_state == state)
        return;

    const FilterState previous = m_state;
    const bool changed = state == Active || previous == Active;

    if (m_state == Pending) {
        m_timer.stop();
        if (state == Idle || state == Ignored) {
            m_replaying = true;
            foreach (QTouchEvent *event, m_events) {
                QCoreApplication::sendEvent(m_window, event);
                if (event->type() == QEvent::TouchBegin && !event->isAccepted())
                    break;
            }
            m_replaying = false;
        }
        qDeleteAll(m_events);
        m_events.clear();
    }

    if (state == Pending) {
        m_edge = -1;
        m_timer.start(m_pressDelay, this);
    }
    m_state = state;
    if (m_state == Idle || m_state == Canceled) {
        if (m_activeTouches > 0) {
            m_activeTouches = 0;
            emit activeTouchesChanged();
        }
    }

    if (changed)
        emit activeChanged();
}

void PeekFilterAttached::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_timer.timerId()) {
        m_timer.stop();
        if (m_state == Pending)
            setState(Ignored);
    } else {
        QObject::timerEvent(event);
    }
}

void PeekFilterAttached::cancelGesture()
{
    if (m_state == Active) {
        while (!m_activeFilters.isEmpty())
            m_activeFilters.takeFirst()->cancelGesture();
    }
    m_touchId = -1;
    qDeleteAll(m_events);
    m_events.clear();
    setState(Canceled);
}

void PeekFilterAttached::capture(QTouchEvent *event)
{
    QTouchEvent *copy = new QTouchEvent(event->type());
    copy->setWindow(event->window());
    copy->setTarget(event->target());
    copy->setDevice(event->device());
    copy->setModifiers(event->modifiers());
    copy->setTouchPoints(event->touchPoints());
    copy->setTouchPointStates(event->touchPointStates());
    copy->setTimestamp(event->timestamp());
    copy->setAccepted(true);
    m_events.append(copy);
}

bool PeekFilterAttached::handleTouchEvent(QTouchEvent *event)
{
    const QList<QTouchEvent::TouchPoint> points = event->touchPoints();

    int activeTouches = 0;
    foreach (const QTouchEvent::TouchPoint &point, points) {
        if (point.state() != Qt::TouchPointReleased)
            ++activeTouches;
    }
    if (m_activeTouches != activeTouches) {
        m_activeTouches = activeTouches;
        emit activeTouchesChanged();
    }

    if (m_state == Ignored)
        return false;

    if (event->type() == QEvent::TouchBegin) {
        if (!m_enabled || points.count() != 1) {
            setState(Ignored);
            return false;
        }

        update();

        const QTouchEvent::TouchPoint &point = points.first();
        const QPoint position = point.pos().toPoint();
        m_areas = 0;
        for (int i = 0; i < 4; ++i) {
            const PeekFilter::Area area = PeekFilter::Area(1 << i);
            if (debugTouch)
                qDebug() << "Touch begin test contains:" << m_regions[i].contains(position) << "area:" << area;
            if (m_regions[i].contains(position)
                    && !(m_keyboardRect.isValid() && m_keyboardRect.contains(position))) {
                m_areas |= area;
            }
        }

        const FilterState state = m_areas ? Pending : Ignored;
        m_timestamp = event->timestamp();
        m_touchId = point.id();
        m_direction = QPointF();
        setState(state);
        if (m_state == Pending)
            capture(event);
        return m_state == Pending;
    }

    if (m_state == Pending)
        capture(event);

    if (event->type() == QEvent::TouchUpdate) {
        if (m_state == Ignored)
            return false;
        if (m_state == Pending && points.count() != 1) {
            setState(Ignored);
            return true;
        }

        QList<QTouchEvent::TouchPoint>::const_iterator point = points.begin();
        for (; point != points.end(); ++point) {
            if (point->id() == m_touchId)
                break;
        }

        if (point != points.end()) {
            const QPointF offset = point->pos() - point->startPos();
            const QPointF directions[] = { QPointF(1, 0), QPointF(0, 1), QPointF(-1, 0), QPointF(0, -1) };

            if (m_state == Pending) {
                if (m_edge != -1) {
                    const PeekFilter::Area area = PeekFilter::Area(m_areas & (1 << m_edge));
                    m_direction = directions[m_edge];
                    setState(Active);

                    for (PeekFilter *filter : m_areaFilters[m_edge]) {
                        const QRegion region = filter->m_regions[m_edge];
                        const QPoint position = point->startPos().toPoint();
                        if (debugTouch)
                            qDebug() << "Capturing test contains:" << region.contains(position) << position;
                        if (region.contains(position)) {
                            m_activeFilters.append(filter);
                            filter->startGesture(PeekFilter::Area(1 << ((m_edge + filter->m_rotation) & 3)), area);
                        }
                    }
                } else {
                    for (int i = 0; i < 4; ++i) {
                        const qreal distance = QPointF::dotProduct(offset, directions[i]);
                        if (distance >= m_startDragDistance) {
                            if (!(m_areas & (1 << i))) {
                                setState(Ignored);
                                return true;
                            }
                            m_edge = i;
                            const qreal velocity = distance / (event->timestamp() - m_timestamp) * 1000;
                            m_offset = velocity >= m_velocityLimit ? 0 : distance;
                            if (debugTouch)
                                qDebug() << "Activation threshold:" << m_offset << "velocity:" << velocity << "velocity limit:" << m_velocityLimit;
                            break;
                        }
                    }
                }
            }

            if (m_state == Active)
                updateGesture(offset);
        } else {
            foreach (PeekFilter *filter, m_activeFilters)
                filter->updateGesture(0, 0);
        }
    } else if (event->type() == QEvent::TouchEnd) {
        if (m_state == Ignored) {
            setState(Idle);
            return false;
        }
        if (m_state == Active) {
            for (const QTouchEvent::TouchPoint &point : points) {
                if (point.id() == m_touchId) {
                    updateGesture(point.pos() - point.startPos());
                    break;
                }
            }
            while (!m_activeFilters.isEmpty())
                m_activeFilters.takeFirst()->finishGesture();
        }
        setState(Idle);
    }
    return true;
}

static QString touchEventString(QTouchEvent *event)
{
    static const int typeEnum = QEvent::staticMetaObject.indexOfEnumerator("Type");
    const QString type = QEvent::staticMetaObject.enumerator(typeEnum).valueToKey(event->type());

    QString string;
    QTextStream stream(&string);
    stream << "QTouchEvent(" << type << " states: " << event->touchPointStates();

    const QList<QTouchEvent::TouchPoint> points = event->touchPoints();
    const int count = points.count();
    stream << ", " << count << " points: ";
    for (int i = 0; i < count; ++i) {
        const QTouchEvent::TouchPoint point = points.at(i);
        stream << point.id();
        switch (point.state()) {
        case Qt::TouchPointPressed:
            stream << " pressed";
            break;
        case Qt::TouchPointMoved:
            stream << " moved";
            break;
        case Qt::TouchPointStationary:
            stream << " stationary";
            break;
        case Qt::TouchPointReleased:
            stream << " released";
            break;
        }
        const QRectF rect = point.rect();
        stream << " rect(" << rect.x() << ',' << rect.y() << ' ' << rect.width() << 'x' << rect.height() << ")"
               << " pressure(" << point.pressure() << ")"
               << " velocity(" << point.velocity().x() << "," << point.velocity().y() << ")"
               << " pos(" << point.pos().x() << "," << point.pos().y() << ")"
               << " lastpos(" << point.lastPos().x() << "," << point.lastPos().y() << ")"
               << " startpos(" << point.startPos().x() << "," << point.startPos().y() << ")";
        if (i != count - 1)
            stream << ", ";
    }
    stream << ')';
    return string;
}

bool PeekFilterAttached::eventFilter(QObject *object, QEvent *event)
{
    if (debugTouch) {
        switch (event->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
            qDebug() << touchEventString(static_cast<QTouchEvent *>(event)) << "state:" << m_state << object;
            break;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::TouchCancel:
            qDebug() << event << object;
            break;
        default:
            break;
        }
    }

    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
        if (m_state == Canceled)
            setState(Idle);
        break;
    case QEvent::MouseMove:
    case QEvent::TouchUpdate:
        if (m_state == Idle)
            return true;
        if (m_state == Canceled)
            return false;
        break;
    case QEvent::MouseButtonRelease:
    case QEvent::TouchEnd:
        if (m_state == Ignored) {
            setState(Idle);
            return false;
        }
        if (m_state == Idle || m_state == Canceled)
            return false;
        break;
    case QEvent::TouchCancel:
        if (m_state == Active) {
            while (!m_activeFilters.isEmpty())
                m_activeFilters.takeFirst()->cancelGesture();
        }
        setState(Canceled);
        return false;
    default:
        return false;
    }

    if (m_replaying)
        return false;

    QEvent::Type type;
    Qt::TouchPointState state;
    switch (event->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
        return handleTouchEvent(static_cast<QTouchEvent *>(event));
    case QEvent::MouseButtonPress:
        type = QEvent::TouchBegin;
        state = Qt::TouchPointPressed;
        break;
    case QEvent::MouseMove:
        type = QEvent::TouchUpdate;
        state = Qt::TouchPointMoved;
        break;
    case QEvent::MouseButtonRelease:
        type = QEvent::TouchEnd;
        state = Qt::TouchPointReleased;
        break;
    default:
        return false;
    }

    QMouseEvent *mouse = static_cast<QMouseEvent *>(event);
    QTouchEvent::TouchPoint point(0);
    point.setState(state);
    point.setPos(mouse->pos());
    point.setScreenPos(mouse->screenPos());
    point.setScenePos(mouse->globalPos());
    if (event->type() == QEvent::MouseButtonPress)
        m_pressPosition = mouse->pos();
    point.setStartPos(m_pressPosition);

    if (!m_touchDevice) {
        m_touchDevice = new QTouchDevice;
        QWindowSystemInterface::registerTouchDevice(m_touchDevice);
    }

    QTouchEvent touch(type, m_touchDevice, Qt::NoModifier, state,
                      QList<QTouchEvent::TouchPoint>() << point);
    return handleTouchEvent(&touch);
}
