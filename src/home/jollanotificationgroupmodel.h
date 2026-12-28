// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QAbstractListModel>
#include <QMap>
#include <QMetaProperty>
#include <QPair>

#include "notificationgroup.h"

class JollaNotificationGroupModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QAbstractListModel *sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(QString groupProperty READ groupProperty WRITE setGroupProperty NOTIFY groupPropertyChanged)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemCountChanged)
    Q_PROPERTY(bool populated READ populated NOTIFY populatedChanged)

public:
    explicit JollaNotificationGroupModel(QObject *parent = nullptr);
    ~JollaNotificationGroupModel() override;

    QAbstractListModel *sourceModel() const;
    void setSourceModel(QAbstractListModel *source);
    QString groupProperty() const;
    void setGroupProperty(const QString &property);
    int itemCount() const;
    bool populated() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void sourceModelChanged();
    void groupPropertyChanged();
    void itemCountChanged();
    void populatedChanged(bool);
    void clearRequested();

private slots:
    void sourcePopulatedChanged(bool);
    void sourceRowsInserted(const QModelIndex &, int start, int end);
    void sourceRowsAboutToBeRemoved(const QModelIndex &, int start, int end);
    void sourceRowsAboutToBeMoved(const QModelIndex &, int start, int end, const QModelIndex &, int);
    void sourceDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight);
    void sourceAboutToBeReset();
    void sourceReset();

public:
    Q_INVOKABLE NotificationGroup *get(int row) const;
    Q_INVOKABLE int indexOf(NotificationGroup *group) const;

protected:
    virtual int insertionRow(NotificationGroup *group, int oldRow) const;
    virtual QPair<NotificationGroup *, bool> findGroup(LipstickNotification *notification);

private:
    void insertNotification(LipstickNotification *notification, NotificationGroup *group, bool newGroup);
    QVariant groupKey(LipstickNotification *notification);
    void addNotification(LipstickNotification *notification);
    LipstickNotification *notificationAt(int row) const;
    void removeNotifications(const QList<LipstickNotification *> &notifications);
    void removeGroupMembers(const QList<LipstickNotification *> &members,
                            NotificationGroup *group, int row);
    void removeGroupMember(LipstickNotification *notification, NotificationGroup *group, int row);
    void updateNotification(LipstickNotification *notification);
    void updateNotification(LipstickNotification *notification, NotificationGroup *group, int row);
    void connectSource();
    void clearGroups();
    void synchronizeGroups();

    QAbstractListModel *m_source;
    int m_sourceRole;
    QMetaProperty m_sourcePopulated;
    bool m_connected;
    bool m_resetting = false;
    QString m_groupProperty;
    QMetaProperty m_notificationProperty;
    QList<NotificationGroup *> m_groups;
    QMap<QVariant, NotificationGroup *> m_groupsByKey;
};
