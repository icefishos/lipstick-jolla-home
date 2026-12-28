// SPDX-License-Identifier: LGPL-2.1-only

#include "switchermodel.h"
#include "jollasysteminfo.h"

#include <QWaylandSurface>
#include <lipstickcompositorwindow.h>

SwitcherModel::SwitcherModel() = default;

QObjectListModel *SwitcherModel::partnerspaces() const
{
    return m_partnerspaces;
}

void SwitcherModel::setPartnerspaces(QObjectListModel *model)
{
    if (m_partnerspaces != model) {
        m_partnerspaces = model;
        emit partnerspacesChanged();
    }
}

QQmlListProperty<LauncherItem> SwitcherModel::excludedItems()
{
    return QQmlListProperty<LauncherItem>(this, nullptr, appendExcludedItem,
                                         excludedItemCount, excludedItemAt, clearExcludedItems);
}

void SwitcherModel::appendExcludedItem(QQmlListProperty<LauncherItem> *property, LauncherItem *item)
{
    auto *model = static_cast<SwitcherModel *>(property->object);
    model->m_excludedItems.append(item);
    emit model->excludedItemsChanged();
}

int SwitcherModel::excludedItemCount(QQmlListProperty<LauncherItem> *property)
{
    return static_cast<SwitcherModel *>(property->object)->m_excludedItems.count();
}

LauncherItem *SwitcherModel::excludedItemAt(QQmlListProperty<LauncherItem> *property, int index)
{
    return static_cast<SwitcherModel *>(property->object)->m_excludedItems.at(index);
}

void SwitcherModel::clearExcludedItems(QQmlListProperty<LauncherItem> *property)
{
    auto *model = static_cast<SwitcherModel *>(property->object);
    model->m_excludedItems.clear();
    emit model->excludedItemsChanged();
}

bool SwitcherModel::approveWindow(LipstickCompositorWindow *window)
{
    if (window->category() == QLatin1String("silica-cover"))
        return true;

    if (window->isInProcess() || !window->category().isEmpty()
            || !window->surface() || window->surface()->transientParent())
        return false;

    if (m_partnerspaces) {
        for (int i = 0; i < m_partnerspaces->itemCount(); ++i) {
            if (JollaSystemInfo::isWindowForLauncherItem(window, qobject_cast<LauncherItem *>(m_partnerspaces->get(i))))
                return false;
        }
    }

    for (LauncherItem *item : m_excludedItems) {
        if (JollaSystemInfo::isWindowForLauncherItem(window, item))
            return false;
    }

    return true;
}
