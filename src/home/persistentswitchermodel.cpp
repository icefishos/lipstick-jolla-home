// SPDX-License-Identifier: LGPL-2.1-only

#include "persistentswitchermodel.h"

#include "launchermatching.h"
#include "switchermodel.h"

#include <QDebug>
#include <QWaylandSurface>
#include <lipstickcompositor.h>
#include <lipstickcompositorwindow.h>

PersistentSwitcherModel::PersistentSwitcherModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

PersistentSwitcherModel::~PersistentSwitcherModel()
{
}

QObject *PersistentSwitcherModel::model() const
{
    return m_model;
}

int PersistentSwitcherModel::rowCount(const QModelIndex &) const
{
    return m_entries.size();
}

int PersistentSwitcherModel::itemCount() const
{
    return rowCount();
}

int PersistentSwitcherModel::windowId(int index) const
{
    return m_entries.at(index).windowId;
}

QHash<int, QByteArray> PersistentSwitcherModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[WindowRole] = "window";
    roles[ProcessIdRole] = "processId";
    roles[TitleRole] = "title";
    roles[RunningRole] = "running";
    roles[PendingRole] = "pending";
    roles[LauncherItemRole] = "launcherItem";
    return roles;
}

QVariant PersistentSwitcherModel::data(const QModelIndex &index, int role) const
{
    const int row = index.row();
    if (row < 0 || row >= m_entries.count())
        return QVariant();

    const Entry &entry = m_entries.at(row);
    switch (role) {
    case WindowRole:
        return entry.windowId;
    case ProcessIdRole:
        if (entry.sourceRow < 0)
            return -1;
        return m_model->data(m_model->index(entry.sourceRow, 0), ProcessIdRole);
    case TitleRole:
        if (entry.sourceRow < 0)
            return QString("");
        return m_model->data(m_model->index(entry.sourceRow, 0), TitleRole);
    case RunningRole:
        return entry.sourceRow != -1;
    case PendingRole:
        return entry.pending;
    case LauncherItemRole:
        return QVariant::fromValue(static_cast<QObject *>(entry.launcher.data()));
    default:
        return QVariant();
    }
}

void PersistentSwitcherModel::setModel(QObject *model)
{
    if (model == m_model)
        return;

    if (m_model) {
        disconnect(m_model, SIGNAL(rowsInserted(const QModelIndex&,int,int)), this, SLOT(handleRowsInserted(QModelIndex,int,int)));
        disconnect(m_model, SIGNAL(rowsMoved(const QModelIndex&,int,int,const QModelIndex&,int)), this, SLOT(handleRowsMoved(QModelIndex,int,int,QModelIndex,int)));
        disconnect(m_model, SIGNAL(rowsRemoved(const QModelIndex&,int,int)), this, SLOT(handleRowsRemoved(QModelIndex,int,int)));
        disconnect(m_model, SIGNAL(dataChanged(const QModelIndex&,const QModelIndex&,const QVector<int>&)), this, SLOT(handleDataChanged(const QModelIndex&,const QModelIndex&,const QVector<int>&)));
        disconnect(m_model, SIGNAL(modelReset()), this, SLOT(handleReset()));
    }

    m_model = qobject_cast<SwitcherModel *>(model);
    if (model && !m_model)
        qWarning() << "PersistentSwitcherModel expects a SwitcherModel model type";

    if (m_model) {
        connect(m_model, SIGNAL(rowsInserted(const QModelIndex&,int,int)), this, SLOT(handleRowsInserted(QModelIndex,int,int)));
        connect(m_model, SIGNAL(rowsMoved(const QModelIndex&,int,int,const QModelIndex&,int)), this, SLOT(handleRowsMoved(QModelIndex,int,int,QModelIndex,int)));
        connect(m_model, SIGNAL(rowsRemoved(const QModelIndex&,int,int)), this, SLOT(handleRowsRemoved(QModelIndex,int,int)));
        connect(m_model, SIGNAL(dataChanged(const QModelIndex&,const QModelIndex&,const QVector<int>&)), this, SLOT(handleDataChanged(const QModelIndex&,const QModelIndex&,const QVector<int>&)));
        connect(m_model, SIGNAL(modelReset()), this, SLOT(handleReset()));
    }
    handleReset();
    emit modelChanged();
}

void PersistentSwitcherModel::resetEntries()
{
    m_entries.clear();
    if (m_model) {
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const int id = m_model->data(m_model->index(row, 0), WindowRole).toInt();
            m_entries.append(Entry{id, row, false, false, false, nullptr});
        }
    }
}

void PersistentSwitcherModel::handleReset()
{
    beginResetModel();
    resetEntries();
    endResetModel();
    emit itemCountChanged();
}

void PersistentSwitcherModel::append(LauncherItem *item)
{
    beginInsertRows(QModelIndex(), rowCount(), rowCount());
    m_entries.append(Entry{0, -1, true, true, false, item});
    endInsertRows();
    emit itemAdded(rowCount() - 1);
    emit itemCountChanged();
}

void PersistentSwitcherModel::move(int oldRow, int newRow)
{
    if (oldRow < 0 || oldRow >= rowCount() || newRow < 0 || newRow >= rowCount())
        return;

    beginMoveRows(QModelIndex(), oldRow, oldRow, QModelIndex(),
                  oldRow < newRow ? newRow + 1 : newRow);
    m_entries.move(oldRow, newRow);
    endMoveRows();
}

void PersistentSwitcherModel::remove(int index)
{
    beginRemoveRows(QModelIndex(), index, index);
    if (index >= 0 && index < m_entries.count())
        m_entries.removeAt(index);
    endRemoveRows();
}

void PersistentSwitcherModel::setLauncherItem(int idx, LauncherItem *item)
{
    Entry &entry = m_entries[idx];
    entry.launcher = item;
    entry.ownsLauncher = false;
    emit dataChanged(index(idx, 0), index(idx, 0), QVector<int>() << LauncherItemRole);
}

void PersistentSwitcherModel::setRetainCover(int idx, bool retain)
{
    m_entries[idx].retain = retain;
}

int PersistentSwitcherModel::findInactiveCover(LauncherItem *item) const
{
    for (int row = 0; row < m_entries.count(); ++row) {
        const Entry &entry = m_entries.at(row);
        if (entry.sourceRow == -1 && entry.launcher && entry.launcher->fileID() == item->fileID())
            return row;
    }
    return -1;
}

int PersistentSwitcherModel::findCover(LauncherItem *item) const
{
    for (int row = 0; item && row < m_entries.count(); ++row) {
        LauncherItem *launcher = m_entries.at(row).launcher;
        if (launcher && launcher->filePath() == item->filePath())
            return row;
    }
    return -1;
}

int PersistentSwitcherModel::findCoverForPid(int pid) const
{
    int match = -1;
    int bestScore = 0;
    for (int row = 0; row < m_entries.count(); ++row) {
        const Entry &entry = m_entries.at(row);
        if (entry.sourceRow == -1 && entry.launcher) {
            const int score = scoreCommandForPid(pid, entry.launcher->exec(), false);
            if (score > bestScore) {
                bestScore = score;
                match = row;
            }
        }
    }

    if (match >= 0)
        return match;

    const QString file = desktopFileForPid(pid);
    if (!file.isEmpty()) {
        for (int row = 0; row < m_entries.count(); ++row) {
            const Entry &entry = m_entries.at(row);
            if (entry.sourceRow == -1 && entry.launcher && entry.launcher->filePath() == file)
                return row;
        }
    }
    return -1;
}

int PersistentSwitcherModel::findCoverForPackage(const QString &package) const
{
    if (!package.isEmpty()) {
        for (int row = 0; row < m_entries.count(); ++row) {
            const Entry &entry = m_entries.at(row);
            if (entry.sourceRow == -1 && entry.launcher
                    && entry.launcher->readValue("X-apkd-packageName") == package)
                return row;
        }
    }
    return -1;
}

void PersistentSwitcherModel::handleRowsInserted(const QModelIndex &, int start, int end)
{
    if (m_model->itemCount() != end + 1)
        qFatal("PersistentSwitcherModel only handles appending windows");

    auto *compositor = LipstickCompositor::instance();
    for (int row = start; row <= end; ++row) {
        const int id = m_model->data(m_model->index(row, 0), WindowRole).toInt();
        const int pid = m_model->data(m_model->index(row, 0), ProcessIdRole).toInt();
        int cover = findCoverForPid(pid);
        if (cover < 0) {
            auto *window = qobject_cast<LipstickCompositorWindow *>(compositor->windowForId(id));
            if (window && window->surface())
                cover = findCoverForPackage(window->surface()->className());
        }
        if (cover >= 0) {
            Entry &entry = m_entries[cover];
            entry.windowId = id;
            entry.sourceRow = row;
            entry.pending = false;
            emit dataChanged(index(cover, 0), index(cover, 0));
        } else {
            const int position = itemCount();
            beginInsertRows(QModelIndex(), position, position);
            Entry entry{id, row, false, false, false, nullptr};
            auto *launcher = new LauncherItem(desktopFileForPid(pid));
            if (launcher->isValid() && !launcher->mimeType().isEmpty() && launcher->dBusActivated()) {
                launcher->setIsLaunching(true);
                entry.ownsLauncher = true;
                entry.launcher = launcher;
            } else {
                delete launcher;
            }
            m_entries.append(entry);
            endInsertRows();
            emit itemAdded(rowCount() - 1);
            emit itemCountChanged();
        }
    }
}

void PersistentSwitcherModel::handleRowsMoved(const QModelIndex &, int, int,
                                              const QModelIndex &, int)
{
    qFatal("PersistentSwitcherModel::handleRowsMoved is unimplmented");
}

void PersistentSwitcherModel::handleRowsRemoved(const QModelIndex &, int start, int end)
{
    auto it = m_entries.begin();
    while (it != m_entries.end()) {
        if (it->sourceRow > end) {
            it->sourceRow -= end - start + 1;
        } else if (it->sourceRow >= start) {
            const int row = it - m_entries.begin();
            if (it->launcher && it->retain) {
                it->sourceRow = -1;
                emit dataChanged(index(row, 0), index(row, 0));
            } else {
                if (it->ownsLauncher)
                    delete it->launcher.data();
                beginRemoveRows(QModelIndex(), row, row);
                it = m_entries.erase(it);
                endRemoveRows();
                emit itemCountChanged();
                continue;
            }
        }
        ++it;
    }
}

void PersistentSwitcherModel::handleDataChanged(const QModelIndex &topLeft,
                                                const QModelIndex &bottomRight,
                                                const QVector<int> &roles)
{
    for (int row = 0; row < m_entries.count(); ++row) {
        const int sourceRow = m_entries[row].sourceRow;
        if (sourceRow >= topLeft.row() && sourceRow <= bottomRight.row())
            emit dataChanged(index(row, 0), index(row, 0), roles);
    }
}

void PersistentSwitcherModel::cleanupPending()
{
    for (int row = 0; row < m_entries.count(); ) {
        const Entry &entry = m_entries.at(row);
        if (entry.pending && (!entry.launcher || entry.launcher->exec().isEmpty())) {
            beginRemoveRows(QModelIndex(), row, row);
            m_entries.removeAt(row);
            endRemoveRows();
        } else {
            ++row;
        }
    }
}
