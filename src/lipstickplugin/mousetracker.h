// SPDX-License-Identifier: LGPL-2.1-only

#ifndef MOUSETRACKER_H
#define MOUSETRACKER_H

#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <qqml.h>

class MouseTracker : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(qreal mouseX READ mouseX NOTIFY mouseXChanged)
    Q_PROPERTY(qreal mouseY READ mouseY NOTIFY mouseYChanged)
public:
    explicit MouseTracker(QQuickItem *parent = 0);
    ~MouseTracker();

    bool available() const;
    qreal mouseX() const;
    qreal mouseY() const;

    bool eventFilter(QObject *object, QEvent *event) override;

signals:
    void mouseXChanged();
    void mouseYChanged();
    void availableChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private slots:
    void handleAvailable(const QString &state);

protected slots:
    void handleEnabled();

private:
    QPointer<QQuickWindow> m_window;
    QPointF m_position;
    bool m_available;
};

QML_DECLARE_TYPE(MouseTracker)

#endif
