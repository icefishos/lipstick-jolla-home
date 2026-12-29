// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QAbstractProxyModel>
#include <QBasicTimer>
#include <QList>

class MruSortedModel : public QAbstractProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QObject *model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit MruSortedModel(QObject *parent = nullptr);

    QObject *model() const;
    void setModel(QObject *model);
    int count() const;

    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex mapToSource(const QModelIndex &index) const override;
    QModelIndex mapFromSource(const QModelIndex &index) const override;

signals:
    void modelChanged();
    void countChanged();

private slots:
    void handleRowsInserted(const QModelIndex &, int start, int end);
    void handleRowsMoved(const QModelIndex &, int sourceStart, int sourceEnd,
                         const QModelIndex &, int destinationRow);
    void handleRowsRemoved(const QModelIndex &, int start, int end);
    void handleReset();

public:
    Q_INVOKABLE void touch(int index);
    Q_INVOKABLE int mapRowToSource(int row);

private:
    void dumpMap() const;

    QList<int> m_rows;
    QBasicTimer m_timer;
};
