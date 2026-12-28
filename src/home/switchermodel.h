// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QPointer>
#include <QQmlListProperty>
#include <QVector>
#include <launcheritem.h>
#include <qobjectlistmodel.h>
#include <windowmodel.h>


class SwitcherModel : public WindowModel
{
    Q_OBJECT
    Q_PROPERTY(QObjectListModel *partnerspaces READ partnerspaces WRITE setPartnerspaces NOTIFY partnerspacesChanged)
    Q_PROPERTY(QQmlListProperty<LauncherItem> excludedItems READ excludedItems NOTIFY excludedItemsChanged)

public:
    SwitcherModel();

    QObjectListModel *partnerspaces() const;
    void setPartnerspaces(QObjectListModel *model);
    QQmlListProperty<LauncherItem> excludedItems();

signals:
    void partnerspacesChanged();
    void excludedItemsChanged();

protected:
    bool approveWindow(LipstickCompositorWindow *window) override;

private:
    static void appendExcludedItem(QQmlListProperty<LauncherItem> *property, LauncherItem *item);
    static int excludedItemCount(QQmlListProperty<LauncherItem> *property);
    static LauncherItem *excludedItemAt(QQmlListProperty<LauncherItem> *property, int index);
    static void clearExcludedItems(QQmlListProperty<LauncherItem> *property);

    QPointer<QObjectListModel> m_partnerspaces;
    QVector<LauncherItem *> m_excludedItems;
};
