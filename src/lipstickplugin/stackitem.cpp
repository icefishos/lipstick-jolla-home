// SPDX-License-Identifier: LGPL-2.1-only

#include "stackitem.h"

StackItem::StackItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    connect(this, &QQuickItem::childrenChanged, this, &StackItem::itemsChanged);
}

StackItem::~StackItem()
{
}

void StackItem::prependItem(QQuickItem *item)
{
    insertItemBefore(childItems().value(0), item);
}

void StackItem::appendItem(QQuickItem *item)
{
    item->setParentItem(this);
}

void StackItem::insertItemBefore(QQuickItem *before, QQuickItem *item)
{
    item->setParentItem(this);
    if (before && before != item)
        item->stackBefore(before);
}

QQuickItem *StackItem::firstItem() const
{
    const QList<QQuickItem *> children = childItems();
    return !children.isEmpty() ? children.first() : 0;
}

QQuickItem *StackItem::lastItem() const
{
    const QList<QQuickItem *> children = childItems();
    return !children.isEmpty() ? children.last() : 0;
}

QQuickItem *StackItem::lastItemAfter(QQuickItem *after)
{
    const QList<QQuickItem *> children = childItems();
    for (int i = children.count() - 1; i >= 0; --i) {
        QQuickItem *child = children.at(i);
        if (child != after)
            return child;
    }
    return 0;
}
