// SPDX-License-Identifier: LGPL-2.1-only

#ifndef PEEKFILTER_H
#define PEEKFILTER_H

#include <QBasicTimer>
#include <QList>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegion>
#include <QTimer>
#include <QTouchDevice>
#include <QTouchEvent>
#include <qqml.h>

class PeekFilterAttached;

class PeekFilter : public QQuickItem
{
    Q_OBJECT
    Q_ENUMS(AreaIndex)
    Q_FLAGS(Areas)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(qreal absoluteProgress READ absoluteProgress NOTIFY progressChanged)
    Q_PROPERTY(qreal threshold READ threshold WRITE setThreshold NOTIFY thresholdChanged)
    Q_PROPERTY(qreal boundaryWidth READ boundaryWidth WRITE setBoundaryWidth NOTIFY boundaryWidthChanged)
    Q_PROPERTY(qreal boundaryHeight READ boundaryHeight WRITE setBoundaryHeight NOTIFY boundaryHeightChanged)
    Q_PROPERTY(qreal extraGestureThreshold READ extraGestureThreshold WRITE setExtraGestureThreshold NOTIFY extraGestureThresholdChanged)
    Q_PROPERTY(int extraGestureDuration READ extraGestureDuration WRITE setExtraGestureDuration NOTIFY extraGestureDurationChanged)
    Q_PROPERTY(bool extraGestureThresholdExceeded READ extraGestureThresholdExceeded NOTIFY extraGestureThresholdExceededChanged)
    Q_PROPERTY(bool leftEnabled READ isLeftEnabled WRITE setLeftEnabled NOTIFY leftEnabledChanged)
    Q_PROPERTY(bool rightEnabled READ isRightEnabled WRITE setRightEnabled NOTIFY rightEnabledChanged)
    Q_PROPERTY(bool topEnabled READ isTopEnabled WRITE setTopEnabled NOTIFY topEnabledChanged)
    Q_PROPERTY(bool bottomEnabled READ isBottomEnabled WRITE setBottomEnabled NOTIFY bottomEnabledChanged)
    Q_PROPERTY(qreal leftAcceptMargin READ leftAcceptMargin WRITE setLeftAcceptMargin RESET resetLeftAcceptMargin NOTIFY leftAcceptMarginChanged)
    Q_PROPERTY(qreal rightAcceptMargin READ rightAcceptMargin WRITE setRightAcceptMargin RESET resetRightAcceptMargin NOTIFY rightAcceptMarginChanged)
    Q_PROPERTY(qreal topAcceptMargin READ topAcceptMargin WRITE setTopAcceptMargin RESET resetTopAcceptMargin NOTIFY topAcceptMarginChanged)
    Q_PROPERTY(qreal bottomAcceptMargin READ bottomAcceptMargin WRITE setBottomAcceptMargin RESET resetBottomAcceptMargin NOTIFY bottomAcceptMarginChanged)
    Q_PROPERTY(QRectF notchArea READ notchArea WRITE setNotchArea RESET resetNotchArea NOTIFY notchAreaChanged)
    Q_PROPERTY(qreal leftRejectMargin READ leftRejectMargin WRITE setLeftRejectMargin NOTIFY leftRejectMarginChanged)
    Q_PROPERTY(qreal rightRejectMargin READ rightRejectMargin WRITE setRightRejectMargin NOTIFY rightRejectMarginChanged)
    Q_PROPERTY(qreal topRejectMargin READ topRejectMargin WRITE setTopRejectMargin NOTIFY topRejectMarginChanged)
    Q_PROPERTY(qreal bottomRejectMargin READ bottomRejectMargin WRITE setBottomRejectMargin NOTIFY bottomRejectMarginChanged)
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
    Q_PROPERTY(bool leftActive READ isLeftActive NOTIFY leftActiveChanged)
    Q_PROPERTY(bool rightActive READ isRightActive NOTIFY rightActiveChanged)
    Q_PROPERTY(bool topActive READ isTopActive NOTIFY topActiveChanged)
    Q_PROPERTY(bool bottomActive READ isBottomActive NOTIFY bottomActiveChanged)
    Q_PROPERTY(bool windowLeftActive READ isWindowLeftActive NOTIFY windowLeftActiveChanged)
    Q_PROPERTY(bool windowRightActive READ isWindowRightActive NOTIFY windowRightActiveChanged)
    Q_PROPERTY(bool windowTopActive READ isWindowTopActive NOTIFY windowTopActiveChanged)
    Q_PROPERTY(bool windowBottomActive READ isWindowBottomActive NOTIFY windowBottomActiveChanged)
    Q_PROPERTY(Qt::ScreenOrientation orientation READ orientation WRITE setOrientation RESET resetOrientation NOTIFY orientationChanged)
public:
    enum AreaIndex {
        LeftIndex,
        TopIndex,
        RightIndex,
        BottomIndex
    };

    enum Area {
        NoArea = 0x00,
        Left = 0x01,
        Top = 0x02,
        Right = 0x04,
        Bottom = 0x08
    };
    Q_ENUM(Area)
    Q_DECLARE_FLAGS(Areas, Area)

    explicit PeekFilter(QQuickItem *parent = 0);
    ~PeekFilter();

    qreal progress() const { return m_progress; }
    qreal absoluteProgress() const { return m_absoluteProgress; }

    qreal threshold() const { return m_threshold; }
    void setThreshold(qreal threshold, bool isExplicit = true);
    void resetThreshold();

    qreal boundaryWidth() const { return m_boundaryWidth; }
    void setBoundaryWidth(qreal width, bool isExplicit = true);
    void resetBoundaryWidth();

    qreal boundaryHeight() const { return m_boundaryHeight; }
    void setBoundaryHeight(qreal height, bool isExplicit = true);
    void resetBoundaryHeight();

    qreal extraGestureThreshold() const;
    void setExtraGestureThreshold(qreal threshold);

    int extraGestureDuration() const;
    void setExtraGestureDuration(int duration);

    bool extraGestureThresholdExceeded() const;

    bool isLeftEnabled() const { return m_enabledAreas & Left; }
    void setLeftEnabled(bool enabled) { setAreaEnabled(Left, enabled); }
    bool isRightEnabled() const { return m_enabledAreas & Right; }
    void setRightEnabled(bool enabled) { setAreaEnabled(Right, enabled); }
    bool isTopEnabled() const { return m_enabledAreas & Top; }
    void setTopEnabled(bool enabled) { setAreaEnabled(Top, enabled); }
    bool isBottomEnabled() const { return m_enabledAreas & Bottom; }
    void setBottomEnabled(bool enabled) { setAreaEnabled(Bottom, enabled); }

    qreal leftAcceptMargin() const { return m_acceptMargins[LeftIndex]; }
    void setLeftAcceptMargin(qreal margin) { setAcceptMargin(LeftIndex, margin); }
    void resetLeftAcceptMargin() { resetAcceptMargin(LeftIndex); }
    qreal rightAcceptMargin() const { return m_acceptMargins[RightIndex]; }
    void setRightAcceptMargin(qreal margin) { setAcceptMargin(RightIndex, margin); }
    void resetRightAcceptMargin() { resetAcceptMargin(RightIndex); }
    qreal topAcceptMargin() const { return m_acceptMargins[TopIndex]; }
    void setTopAcceptMargin(qreal margin) { setAcceptMargin(TopIndex, margin); }
    void resetTopAcceptMargin() { resetAcceptMargin(TopIndex); }
    qreal bottomAcceptMargin() const { return m_acceptMargins[BottomIndex]; }
    void setBottomAcceptMargin(qreal margin) { setAcceptMargin(BottomIndex, margin); }
    void resetBottomAcceptMargin() { resetAcceptMargin(BottomIndex); }

    QRectF notchArea() const;
    void setNotchArea(const QRectF &area);
    void resetNotchArea();

    qreal leftRejectMargin() const { return m_rejectMargins[LeftIndex]; }
    void setLeftRejectMargin(qreal margin) { setRejectMargin(LeftIndex, margin); }
    qreal rightRejectMargin() const { return m_rejectMargins[RightIndex]; }
    void setRightRejectMargin(qreal margin) { setRejectMargin(RightIndex, margin); }
    qreal topRejectMargin() const { return m_rejectMargins[TopIndex]; }
    void setTopRejectMargin(qreal margin) { setRejectMargin(TopIndex, margin); }
    qreal bottomRejectMargin() const { return m_rejectMargins[BottomIndex]; }
    void setBottomRejectMargin(qreal margin) { setRejectMargin(BottomIndex, margin); }

    bool isActive() const { return m_activeAreas != NoArea; }
    bool isLeftActive() const { return m_activeAreas & Left; }
    bool isRightActive() const { return m_activeAreas & Right; }
    bool isTopActive() const { return m_activeAreas & Top; }
    bool isBottomActive() const { return m_activeAreas & Bottom; }

    bool isWindowLeftActive() const { return m_windowActiveAreas & Left; }
    bool isWindowRightActive() const { return m_windowActiveAreas & Right; }
    bool isWindowTopActive() const { return m_windowActiveAreas & Top; }
    bool isWindowBottomActive() const { return m_windowActiveAreas & Bottom; }

    Qt::ScreenOrientation orientation() const;
    void setOrientation(Qt::ScreenOrientation orientation, bool isExplicit = true);
    void resetOrientation();

    static PeekFilterAttached *qmlAttachedProperties(QObject *object);

signals:
    void gestureStarted();
    void gestureTriggered();
    void gestureCanceled();
    void progressChanged();
    void thresholdChanged();
    void extraGestureThresholdChanged();
    void extraGestureDurationChanged();
    void extraGestureThresholdExceededChanged();
    void extraGestureTriggered();
    void activeChanged();
    void activeAreaChanged();
    void boundaryWidthChanged();
    void boundaryHeightChanged();
    void leftEnabledChanged();
    void rightEnabledChanged();
    void topEnabledChanged();
    void bottomEnabledChanged();
    void leftActiveChanged();
    void rightActiveChanged();
    void topActiveChanged();
    void bottomActiveChanged();
    void leftAcceptMarginChanged();
    void rightAcceptMarginChanged();
    void topAcceptMarginChanged();
    void bottomAcceptMarginChanged();
    void notchAreaChanged();
    void leftRejectMarginChanged();
    void rightRejectMarginChanged();
    void topRejectMarginChanged();
    void bottomRejectMarginChanged();
    void windowLeftActiveChanged();
    void windowRightActiveChanged();
    void windowTopActiveChanged();
    void windowBottomActiveChanged();
    void orientationChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    friend class PeekFilterAttached;

    void setAreaEnabled(Area area, bool enabled);
    void setAreaActive(Area area, Area windowArea);
    void setAcceptMargin(int index, qreal margin, bool isExplicit = true);
    void resetAcceptMargin(int index);
    void setRejectMargin(int index, qreal margin);

    void startGesture(Area area, Area windowArea);
    void updateGesture(qreal delta, qreal offset);
    void finishGesture();
    void cancelGesture();

    QRegion m_regions[4];
    QRectF m_notchArea;
    PeekFilterAttached *m_attached;
    int m_activeAreas;
    int m_windowActiveAreas;
    int m_enabledAreas;
    Qt::ScreenOrientation m_orientation;
    int m_rotation;
    qreal m_rejectMargins[4];
    qreal m_acceptMargins[4];
    qreal m_progress;
    qreal m_absoluteProgress;
    qreal m_boundaryWidth;
    qreal m_boundaryHeight;
    qreal m_threshold;
    qreal m_extraGestureThreshold;
    bool m_explicitAcceptMargins[4];
    bool m_explicitBoundaryWidth;
    bool m_explicitBoundaryHeight;
    bool m_explicitThreshold;
    bool m_explicitOrientation;
    QTimer m_extraGestureTimer;
};

class PeekFilterAttached : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
    Q_PROPERTY(qreal threshold READ threshold WRITE setThreshold NOTIFY thresholdChanged)
    Q_PROPERTY(qreal boundaryWidth READ boundaryWidth WRITE setBoundaryWidth NOTIFY boundaryWidthChanged)
    Q_PROPERTY(qreal boundaryHeight READ boundaryHeight WRITE setBoundaryHeight NOTIFY boundaryHeightChanged)
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(Qt::ScreenOrientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(int pressDelay READ pressDelay WRITE setPressDelay NOTIFY pressDelayChanged)
    Q_PROPERTY(int activeTouches READ activeTouches NOTIFY activeTouchesChanged)
    Q_PROPERTY(qreal keyboardHeight READ keyboardHeight WRITE setKeyboardHeight NOTIFY keyboardHeightChanged)
    Q_PROPERTY(qreal keyboardBoundaryWidth READ keyboardBoundaryWidth WRITE setKeyboardBoundaryWidth NOTIFY keyboardBoundaryWidthChanged)
    Q_PROPERTY(qreal keyboardBoundaryHeight READ keyboardBoundaryHeight WRITE setKeyboardBoundaryHeight NOTIFY keyboardBoundaryHeightChanged)
public:
    enum FilterState {
        Idle,
        Ignored,
        Pending,
        Active,
        Canceled
    };

    explicit PeekFilterAttached(QQuickWindow *window);
    ~PeekFilterAttached();

    bool isActive() const { return m_state == Active; }

    qreal threshold() const { return m_threshold; }
    void setThreshold(qreal threshold);

    qreal boundaryWidth() const { return m_boundaryWidth; }
    void setBoundaryWidth(qreal width);

    qreal boundaryHeight() const { return m_boundaryHeight; }
    void setBoundaryHeight(qreal height);

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    Qt::ScreenOrientation orientation() const { return m_orientation; }
    void setOrientation(Qt::ScreenOrientation orientation);

    int pressDelay() const { return m_pressDelay; }
    void setPressDelay(int delay);

    int activeTouches() const { return m_activeTouches; }

    qreal keyboardHeight() const { return m_keyboardHeight; }
    void setKeyboardHeight(qreal height);

    qreal keyboardBoundaryWidth() const { return m_keyboardBoundaryWidth; }
    void setKeyboardBoundaryWidth(qreal width);

    qreal keyboardBoundaryHeight() const { return m_keyboardBoundaryHeight; }
    void setKeyboardBoundaryHeight(qreal height);

    void addFilter(PeekFilter *filter);
    void removeFilter(PeekFilter *filter);

    Q_INVOKABLE void cancelGesture();

    bool eventFilter(QObject *object, QEvent *event) override;

public slots:
    void invalidate();

signals:
    void thresholdChanged();
    void enabledChanged();
    void activeChanged();
    void boundaryWidthChanged();
    void boundaryHeightChanged();
    void activeTouchesChanged();
    void keyboardHeightChanged();
    void keyboardBoundaryWidthChanged();
    void keyboardBoundaryHeightChanged();
    void orientationChanged();
    void pressDelayChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private slots:
    void onPrimaryOrientationChanged(Qt::ScreenOrientation) { invalidate(); }
    void setState(FilterState);

private:
    friend class PeekFilter;

    void update();
    void updateGesture(const QPointF &offset);
    void capture(QTouchEvent *event);
    bool handleTouchEvent(QTouchEvent *event);

    QQuickWindow *m_window;
    QRegion m_regions[4];
    qreal m_boundaryWidth;
    qreal m_boundaryHeight;
    qreal m_startDragDistance;
    qreal m_threshold;
    qreal m_offset;
    qreal m_velocityLimit;
    Qt::ScreenOrientation m_orientation;
    bool m_enabled;
    // Set by the constructor and never read.
    bool m_unused;
    bool m_replaying;
    bool m_dirty;
    FilterState m_state;
    int m_areas;
    int m_reserved;
    ulong m_timestamp;
    int m_touchId;
    int m_activeTouches;
    int m_pressDelay;
    int m_edge;
    qreal m_keyboardHeight;
    qreal m_keyboardBoundaryWidth;
    qreal m_keyboardBoundaryHeight;
    bool m_explicitKeyboardBoundary;
    QRectF m_keyboardRect;
    QPointF m_direction;
    QList<QTouchEvent *> m_events;
    QList<PeekFilter *> m_filters;
    QList<PeekFilter *> m_activeFilters;
    QList<PeekFilter *> m_areaFilters[4];
    QBasicTimer m_timer;
    QTouchDevice *m_touchDevice;
    QPointF m_pressPosition;
};

QML_DECLARE_TYPEINFO(PeekFilter, QML_HAS_ATTACHED_PROPERTIES)

#endif
