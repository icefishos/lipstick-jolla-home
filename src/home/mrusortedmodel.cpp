// SPDX-License-Identifier: LGPL-2.1-only

#include "mrusortedmodel.h"

#include <QDebug>

MruSortedModel::MruSortedModel(QObject *parent)
    : QAbstractProxyModel(parent)
{
}

QObject *MruSortedModel::model() const
{
    return sourceModel();
}

void MruSortedModel::dumpMap() const
{
    qDebug() << "DUMPMAP BEGIN";
    if (m_rows.size() != sourceModel()->rowCount())
        qDebug() << "   ROW COUNT MISMATCH";
    for (int row = 0; row < m_rows.size(); ++row)
        qDebug() << "    " << row << m_rows.at(row) << data(index(row, 0), Qt::UserRole + 3);
    qDebug() << "DUMPMAP DONE";
}

void MruSortedModel::setModel(QObject *model)
{
    if (model == sourceModel())
        return;

    if (QAbstractItemModel *oldModel = sourceModel()) {
        disconnect(oldModel, SIGNAL(rowsInserted(const QModelIndex&,int,int)), this, SLOT(handleRowsInserted(QModelIndex,int,int)));
        disconnect(oldModel, SIGNAL(rowsMoved(const QModelIndex&,int,int,const QModelIndex&,int)), this, SLOT(handleRowsMoved(QModelIndex,int,int,QModelIndex,int)));
        disconnect(oldModel, SIGNAL(rowsRemoved(const QModelIndex&,int,int)), this, SLOT(handleRowsRemoved(QModelIndex,int,int)));
        disconnect(oldModel, SIGNAL(modelReset()), this, SLOT(handleReset()));
    }

    m_rows.clear();
    auto *newModel = qobject_cast<QAbstractItemModel *>(model);
    if (model && !newModel)
        qWarning() << "MruSortedModel expects a QAbstractItemModel model type";

    if (newModel) {
        for (int i = 0; i < newModel->rowCount(); ++i)
            m_rows.append(i);
        connect(newModel, SIGNAL(rowsInserted(const QModelIndex&,int,int)), this, SLOT(handleRowsInserted(QModelIndex,int,int)));
        connect(newModel, SIGNAL(rowsMoved(const QModelIndex&,int,int,const QModelIndex&,int)), this, SLOT(handleRowsMoved(QModelIndex,int,int,QModelIndex,int)));
        connect(newModel, SIGNAL(rowsRemoved(const QModelIndex&,int,int)), this, SLOT(handleRowsRemoved(QModelIndex,int,int)));
        connect(newModel, SIGNAL(modelReset()), this, SLOT(handleReset()));
    }

    setSourceModel(newModel);
    emit modelChanged();
    emit countChanged();
}

int MruSortedModel::count() const
{
    return rowCount();
}

QModelIndex MruSortedModel::index(int row, int column, const QModelIndex &) const
{
    return row < 0 || column < 0 ? QModelIndex() : createIndex(row, column);
}

QModelIndex MruSortedModel::parent(const QModelIndex &) const
{
    return QModelIndex();
}

int MruSortedModel::rowCount(const QModelIndex &) const
{
    return sourceModel() ? sourceModel()->rowCount() : 0;
}

int MruSortedModel::columnCount(const QModelIndex &) const
{
    return sourceModel() ? sourceModel()->columnCount() : 0;
}

[[gnu::optimize("no-crossjumping")]]
QModelIndex MruSortedModel::mapToSource(const QModelIndex &proxyIndex) const
{
    const int row = proxyIndex.row();
    if (row < 0 || row >= m_rows.size())
        return QModelIndex();
    return index(m_rows.at(row), 0);
}

QModelIndex MruSortedModel::mapFromSource(const QModelIndex &sourceIndex) const
{
    for (int i = 0; i < rowCount(); ++i) {
        if (m_rows.at(i) == sourceIndex.row())
            return index(i, 0);
    }
    return QModelIndex();
}

int MruSortedModel::mapRowToSource(int row)
{
    return mapToSource(index(row, 0)).row();
}

void MruSortedModel::touch(int row)
{
    if (!sourceModel())
        return;
    if (row <= 0 || row >= sourceModel()->rowCount())
        return;

    beginMoveRows(QModelIndex(), row, row, QModelIndex(), 0);
    m_rows.move(row, 0);
    endMoveRows();
}

void MruSortedModel::handleRowsInserted(const QModelIndex &, int start, int end)
{
    beginInsertRows(QModelIndex(), 0, end - start);
    const int count = end - start + 1;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i] >= start)
            m_rows[i] += count;
    }
    for (int i = 0; i < count; ++i)
        m_rows.insert(i, start + i);
    endInsertRows();
    emit countChanged();
}

void MruSortedModel::handleRowsRemoved(const QModelIndex &, int start, int end)
{
    const int count = end - start + 1;
    auto row = m_rows.begin();
    while (row != m_rows.end()) {
        if (*row >= start && *row <= end) {
            const int position = row - m_rows.begin();
            beginRemoveRows(QModelIndex(), position, position);
            row = m_rows.erase(row);
            endRemoveRows();
        } else {
            if (*row > end)
                *row -= count;
            ++row;
        }
    }
    emit countChanged();
}

void MruSortedModel::handleRowsMoved(const QModelIndex &, int sourceStart, int sourceEnd,
                                    const QModelIndex &, int destinationRow)
{
    if (sourceStart != sourceEnd)
        qFatal("MruSortedModel::handleRowsMoved only handles moving one item");

    if (sourceStart < destinationRow)
        --destinationRow;

    int moved = -1;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i] == sourceStart)
            moved = i;
        else if (m_rows[i] > sourceStart)
            --m_rows[i];
    }

    for (int i = 0; i < m_rows.size(); ++i) {
        if (i != moved && m_rows[i] >= destinationRow)
            ++m_rows[i];
    }
    if (moved >= 0)
        m_rows[moved] = destinationRow;
}

void MruSortedModel::handleReset()
{
    beginResetModel();
    m_rows.clear();
    for (int i = 0; i < sourceModel()->rowCount(); ++i)
        m_rows.append(i);
    endResetModel();
    emit countChanged();
}
