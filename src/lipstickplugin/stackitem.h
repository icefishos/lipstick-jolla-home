// SPDX-License-Identifier: LGPL-2.1-only

#ifndef STACKITEM_H
#define STACKITEM_H

#include <QQuickItem>

class StackItem : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QQuickItem *firstItem READ firstItem NOTIFY itemsChanged)
    Q_PROPERTY(QQuickItem *lastItem READ lastItem NOTIFY itemsChanged)
public:
    explicit StackItem(QQuickItem *parent = 0);
    ~StackItem();

    Q_INVOKABLE void prependItem(QQuickItem *item);
    Q_INVOKABLE void appendItem(QQuickItem *item);
    Q_INVOKABLE void insertItemBefore(QQuickItem *before, QQuickItem *item);
    Q_INVOKABLE QQuickItem *lastItemAfter(QQuickItem *after);

    QQuickItem *firstItem() const;
    QQuickItem *lastItem() const;

signals:
    void itemsChanged();
};

#endif
