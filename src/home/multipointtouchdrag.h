// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QQuickItem>

class MultiPointTouchDrag : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(int fingers READ fingers WRITE setFingers NOTIFY fingersChanged)
    Q_PROPERTY(Direction direction READ direction WRITE setDirection NOTIFY directionChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(Qt::ScreenOrientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(float delta READ delta NOTIFY deltaChanged)
    Q_PROPERTY(bool deltaIncreasing READ deltaIncreasing NOTIFY deltaChanged)

public:
    enum Direction { Vertical, Horizontal };
    Q_ENUM(Direction)

    explicit MultiPointTouchDrag(QQuickItem *parent = nullptr);
    ~MultiPointTouchDrag() override;

    int fingers() const;
    void setFingers(int fingers);
    Direction direction() const;
    void setDirection(Direction direction);
    bool active() const;
    Qt::ScreenOrientation orientation() const;
    void setOrientation(Qt::ScreenOrientation orientation);
    float delta() const;
    bool deltaIncreasing() const;

signals:
    void fingersChanged();
    void directionChanged();
    void enabledChanged();
    void activeChanged();
    void orientationChanged();
    void deltaChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void updateFiltering();

private:
    enum DragState { Idle, Rejected, Tracking, Active };
    void resetDelta();
    void setDragState(DragState state);
    bool handleTouch(QTouchEvent *event);

    int m_fingers = 3;
    Direction m_direction = Vertical;
    QQuickWindow *m_window = nullptr;
    bool m_sendingCancel = false;
    float m_threshold;
    Qt::ScreenOrientation m_orientation = Qt::PortraitOrientation;
    DragState m_state = Idle;
    float m_delta = 0;
    bool m_deltaIncreasing = false;
    bool m_filtering = false;
};
