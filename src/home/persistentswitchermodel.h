// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <launcheritem.h>

class SwitcherModel;

class PersistentSwitcherModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QObject *model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemCountChanged)

public:
    explicit PersistentSwitcherModel(QObject *parent = nullptr);
    ~PersistentSwitcherModel() override;

    QObject *model() const;
    void setModel(QObject *model);
    int itemCount() const;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void modelChanged();
    void itemCountChanged();
    void itemAdded(int index);

private slots:
    void handleRowsInserted(const QModelIndex &, int start, int end);
    void handleRowsMoved(const QModelIndex &, int sourceStart, int sourceEnd,
                         const QModelIndex &, int destinationRow);
    void handleRowsRemoved(const QModelIndex &, int start, int end);
    void handleDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight,
                           const QVector<int> &roles);
    void handleReset();

public:
    Q_INVOKABLE int windowId(int index) const;
    Q_INVOKABLE void append(LauncherItem *item);
    Q_INVOKABLE void move(int oldRow, int newRow);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void setLauncherItem(int idx, LauncherItem *item);
    Q_INVOKABLE void setRetainCover(int idx, bool retain);
    Q_INVOKABLE int findInactiveCover(LauncherItem *item) const;
    Q_INVOKABLE int findCover(LauncherItem *item) const;
    Q_INVOKABLE void cleanupPending();

private:
    enum Role {
        WindowRole = Qt::UserRole + 1,
        ProcessIdRole,
        TitleRole,
        RunningRole,
        PendingRole,
        LauncherItemRole,
    };

    struct Entry {
        int windowId;
        int sourceRow;
        bool pending;
        bool retain;
        bool ownsLauncher;
        QPointer<LauncherItem> launcher;
    };

    void resetEntries();
    int findCoverForPid(int pid) const;
    int findCoverForPackage(const QString &package) const;

    SwitcherModel *m_model = nullptr;
    QList<Entry> m_entries;
};
