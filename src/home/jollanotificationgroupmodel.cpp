// SPDX-License-Identifier: LGPL-2.1-only

#include "jollanotificationgroupmodel.h"

#include <QQmlEngine>
#include <algorithm>
#include <limits>
#include <lipsticknotification.h>

namespace {

bool groupPrecedes(const NotificationGroup *a, const NotificationGroup *b)
{
    if (a->priority() != b->priority())
        return a->priority() > b->priority();
    if (a->timestampMilliseconds() != b->timestampMilliseconds())
        return a->timestampMilliseconds() > b->timestampMilliseconds();
    return a->latestNotificationId() > b->latestNotificationId();
}

[[gnu::noinline]]
int findInsertionRow(const QList<NotificationGroup *> &groups, int priority, quint64 timestamp,
                     uint latestId, int limit)
{
    const int end = qMin(groups.size(), limit);
    for (int row = 0; row < end; ++row) {
        const auto *group = groups.at(row);
        const uint groupId = group->latestNotificationId();
        if (groupId == latestId)
            continue;
        if (group->priority() < priority
                || (group->priority() == priority
                    && (group->timestampMilliseconds() < timestamp
                        || (group->timestampMilliseconds() == timestamp && groupId < latestId))))
            return row;
    }
    return end;
}

}

JollaNotificationGroupModel::JollaNotificationGroupModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_source(nullptr)
    , m_sourceRole(-1)
    , m_connected(false)
{
}

JollaNotificationGroupModel::~JollaNotificationGroupModel()
{
    clearGroups();
}

QAbstractListModel *JollaNotificationGroupModel::sourceModel() const
{
    return m_source;
}

QString JollaNotificationGroupModel::groupProperty() const
{
    return m_groupProperty;
}

int JollaNotificationGroupModel::itemCount() const
{
    return m_groups.count();
}

bool JollaNotificationGroupModel::populated() const
{
    bool populated = false;
    if (m_source) {
        populated = true;
        if (m_sourcePopulated.isReadable())
            populated = m_sourcePopulated.read(m_source).toBool();
    }
    return populated;
}

int JollaNotificationGroupModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_groups.count();
}

QVariant JollaNotificationGroupModel::data(const QModelIndex &index, int role) const
{
    const int row = index.row();
    if (row < 0 || row >= m_groups.size())
        return QVariant();

    QObject *object = nullptr;
    if (role == Qt::UserRole + 1)
        object = m_groups.at(row);
    return QVariant::fromValue(object);
}

QHash<int, QByteArray> JollaNotificationGroupModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles.insert(Qt::UserRole + 1, "object");
    return roles;
}

NotificationGroup *JollaNotificationGroupModel::get(int row) const
{
    if (row < 0 || row >= m_groups.size())
        return nullptr;
    NotificationGroup *group = m_groups.at(row);
    QQmlEngine::setObjectOwnership(group, QQmlEngine::CppOwnership);
    return group;
}

int JollaNotificationGroupModel::indexOf(NotificationGroup *group) const
{
    return m_groups.indexOf(group);
}

void JollaNotificationGroupModel::setSourceModel(QAbstractListModel *source)
{
    if (m_source == source)
        return;

    m_resetting = true;
    beginResetModel();
    if (m_source)
        disconnect(m_source, nullptr, this, nullptr);
    clearGroups();
    m_source = source;
    m_sourceRole = source ? source->roleNames().key("object", -1) : -1;
    m_sourcePopulated = source ? source->metaObject()->property(source->metaObject()->indexOfProperty("populated"))
                               : QMetaProperty();
    m_connected = false;
    if (source) {
        connect(source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            m_connected = false;
            m_resetting = true;
            beginResetModel();
            clearGroups();
            m_resetting = false;
            endResetModel();
            emit sourceModelChanged();
            emit itemCountChanged();
            emit populatedChanged(false);
        });
        if (m_sourcePopulated.hasNotifySignal())
            connect(source, SIGNAL(populatedChanged(bool)), this, SLOT(sourcePopulatedChanged(bool)));
        if (populated()) {
            connectSource();
            synchronizeGroups();
        }
    }
    m_resetting = false;
    endResetModel();
    emit sourceModelChanged();
    emit itemCountChanged();
    emit populatedChanged(populated());
}

void JollaNotificationGroupModel::setGroupProperty(const QString &property)
{
    if (m_groupProperty == property)
        return;
    m_groupProperty = property;
    m_notificationProperty = QMetaProperty();
    m_resetting = true;
    beginResetModel();
    clearGroups();
    synchronizeGroups();
    m_resetting = false;
    endResetModel();
    emit itemCountChanged();
    emit groupPropertyChanged();
}

void JollaNotificationGroupModel::connectSource()
{
    if (m_connected)
        return;
    connect(m_source, SIGNAL(rowsInserted(QModelIndex,int,int)),
            this, SLOT(sourceRowsInserted(QModelIndex,int,int)));
    connect(m_source, SIGNAL(rowsAboutToBeRemoved(QModelIndex,int,int)),
            this, SLOT(sourceRowsAboutToBeRemoved(QModelIndex,int,int)));
    connect(m_source, SIGNAL(rowsAboutToBeMoved(QModelIndex,int,int,QModelIndex,int)),
            this, SLOT(sourceRowsAboutToBeMoved(QModelIndex,int,int,QModelIndex,int)));
    connect(m_source, SIGNAL(dataChanged(QModelIndex,QModelIndex,QVector<int>)),
            this, SLOT(sourceDataChanged(QModelIndex,QModelIndex)));
    connect(m_source, SIGNAL(modelAboutToBeReset()), this, SLOT(sourceAboutToBeReset()));
    connect(m_source, SIGNAL(modelReset()), this, SLOT(sourceReset()));
    if (m_source->metaObject()->indexOfSignal("clearRequested()") >= 0)
        connect(m_source, SIGNAL(clearRequested()), this, SIGNAL(clearRequested()));
    m_connected = true;
}

void JollaNotificationGroupModel::sourcePopulatedChanged(bool ready)
{
    if (ready && !m_connected) {
        connectSource();
        synchronizeGroups();
    } else if (m_connected) {
        m_resetting = true;
        beginResetModel();
        clearGroups();
        if (ready)
            synchronizeGroups();
        m_resetting = false;
        endResetModel();
        emit itemCountChanged();
    }
    emit populatedChanged(populated());
}

QVariant JollaNotificationGroupModel::groupKey(LipstickNotification *notification)
{
    if (!m_groupProperty.isEmpty()) {
        if (!m_notificationProperty.isReadable()) {
            const QByteArray name = m_groupProperty.toUtf8();
            const auto &meta = LipstickNotification::staticMetaObject;
            m_notificationProperty = meta.property(meta.indexOfProperty(name.constData()));
        }
        if (m_notificationProperty.isReadable())
            return m_notificationProperty.read(notification);
    }
    return QVariant();
}

int JollaNotificationGroupModel::insertionRow(NotificationGroup *group, int oldRow) const
{
    return findInsertionRow(m_groups, group->priority(), group->timestampMilliseconds(),
                            group->latestNotificationId(), oldRow);
}

QPair<NotificationGroup *, bool> JollaNotificationGroupModel::findGroup(LipstickNotification *notification)
{
    if (!m_groupProperty.isEmpty()) {
        const QVariant key = groupKey(notification);
        if (!key.isNull()) {
            const auto existing = m_groupsByKey.find(key);
            if (existing != m_groupsByKey.end())
                return {existing.value(), false};

            auto *group = new NotificationGroup(key);
            m_groupsByKey.insert(key, group);
            return {group, true};
        }
    }

    return {new NotificationGroup(QVariant()), true};
}

[[gnu::optimize("no-devirtualize-speculatively")]]
void JollaNotificationGroupModel::addNotification(LipstickNotification *notification)
{
    const auto group = findGroup(notification);
    insertNotification(notification, group.first, group.second);
}

void JollaNotificationGroupModel::insertNotification(LipstickNotification *notification, NotificationGroup *group,
                                                      bool newGroup)
{
    if (!notification) {
        if (newGroup)
            delete group;
        return;
    }

    const int previousRow = newGroup ? -1 : m_groups.indexOf(group);
    group->addMember(notification);

    if (newGroup) {
        const int row = insertionRow(group, std::numeric_limits<int>::max());
        beginInsertRows(QModelIndex(), row, row);
        m_groups.insert(row, group);
        endInsertRows();
    } else {
        const int row = insertionRow(group, previousRow);
        if (row < previousRow && beginMoveRows(QModelIndex(), previousRow, previousRow, QModelIndex(), row)) {
            m_groups.move(previousRow, row);
            endMoveRows();
        }
    }
}

void JollaNotificationGroupModel::sourceRowsInserted(const QModelIndex &, int start, int end)
{
    const int previousCount = itemCount();
    for (int row = start; row <= end; ++row)
        addNotification(notificationAt(row));
    if (previousCount != itemCount())
        emit itemCountChanged();
}

// Keep the source model's virtual data lookup in the ARM build.
[[gnu::optimize("no-devirtualize-speculatively")]]
LipstickNotification *JollaNotificationGroupModel::notificationAt(int row) const
{
    return qobject_cast<LipstickNotification *>(
            m_source->data(m_source->index(row, 0), m_sourceRole).value<QObject *>());
}

// Keep QList cleanup out of line as in the reference callback.
[[gnu::optimize("no-inline-functions")]]
void JollaNotificationGroupModel::sourceRowsAboutToBeRemoved(const QModelIndex &, int start, int end)
{
    const int previousCount = itemCount();
    QList<LipstickNotification *> notifications;
    for (int row = start; row <= end; ++row)
        notifications.append(notificationAt(row));
    removeNotifications(notifications);
    if (previousCount != itemCount())
        emit itemCountChanged();
}

void JollaNotificationGroupModel::removeNotifications(const QList<LipstickNotification *> &notifications)
{
    QHash<int, QList<LipstickNotification *>> removals;
    foreach (auto *notification, notifications) {
        for (int row = 0; row < m_groups.size(); ++row) {
            if (m_groups.at(row)->contains(notification)) {
                removals[row].append(notification);
                break;
            }
        }
    }

    auto rows = removals.keys();
    std::sort(rows.begin(), rows.end());
    while (!rows.isEmpty()) {
        const int row = rows.takeLast();
        auto *group = m_groups.at(row);
        const auto members = removals.value(row);
        removeGroupMembers(members, group, row);
    }
}

[[gnu::noinline]]
void JollaNotificationGroupModel::removeGroupMembers(const QList<LipstickNotification *> &members,
                                                     NotificationGroup *group, int row)
{
    if (group->memberCount() != members.size()) {
        int urgency;
        int priority;
        quint64 timestamp;
        if (group->removalChangesOrder(members, urgency, priority, timestamp)) {
            const int destination = findInsertionRow(m_groups, priority, timestamp,
                                                     group->latestNotificationId(),
                                                     std::numeric_limits<int>::max());
            if (destination > row + 1) {
                beginMoveRows({}, row, row, {}, destination);
                m_groups.insert(destination, group);
                m_groups.removeAt(row);
                endMoveRows();
            }
        }
        return group->removeMembers(members);
    } else {
        beginRemoveRows({}, row, row);
        const QVariant &key = group->key();
        if (!key.isNull())
            m_groupsByKey.remove(key);
        m_groups.removeAt(row);
        endRemoveRows();
        return group->deleteLater();
    }
}

[[gnu::noinline, gnu::optimize("no-inline-functions")]]
void JollaNotificationGroupModel::removeGroupMember(LipstickNotification *notification,
                                                    NotificationGroup *group, int row)
{
    QList<LipstickNotification *> members;
    members.append(notification);
    removeGroupMembers(members, group, row);
}

[[gnu::noinline]]
void JollaNotificationGroupModel::updateNotification(LipstickNotification *notification,
                                                     NotificationGroup *group, int row)
{
    const auto replacement = findGroup(notification);
    if (replacement.first != group) {
        removeGroupMember(notification, group, row);
        insertNotification(notification, replacement.first, replacement.second);
        return;
    }

    group->updateProperties();
    const int destination = insertionRow(group, std::numeric_limits<int>::max());
    if (destination < row) {
        beginMoveRows({}, row, row, {}, destination);
        m_groups.removeAt(row);
        m_groups.insert(destination, group);
    } else if (destination > row + 1) {
        beginMoveRows({}, row, row, {}, destination);
        m_groups.insert(destination, group);
        m_groups.removeAt(row);
    } else {
        return;
    }
    endMoveRows();
}

[[gnu::noinline]]
void JollaNotificationGroupModel::updateNotification(LipstickNotification *notification)
{
    auto it = m_groups.begin();
    const auto end = m_groups.end();
    for (; it != end; ++it) {
        auto *group = *it;
        if (group->contains(notification)) {
            updateNotification(notification, group, int(it - m_groups.begin()));
            return;
        }
    }
}

void JollaNotificationGroupModel::sourceRowsAboutToBeMoved(const QModelIndex &, int start, int end,
                                                         const QModelIndex &, int)
{
    const int previousCount = itemCount();
    for (int row = start; row <= end; ++row)
        updateNotification(notificationAt(row));
    if (previousCount != itemCount())
        emit itemCountChanged();
}

void JollaNotificationGroupModel::sourceDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight)
{
    const int previousCount = itemCount();
    int row = topLeft.row();
    const int end = bottomRight.row();
    while (row <= end)
        updateNotification(notificationAt(row++));
    if (previousCount != itemCount())
        emit itemCountChanged();
}

void JollaNotificationGroupModel::sourceAboutToBeReset()
{
    m_resetting = true;
    beginResetModel();
    clearGroups();
}

void JollaNotificationGroupModel::sourceReset()
{
    synchronizeGroups();
    m_resetting = false;
    endResetModel();
    emit itemCountChanged();
}

void JollaNotificationGroupModel::clearGroups()
{
    m_groupsByKey.clear();
    qDeleteAll(m_groups);
    m_groups.clear();
}

void JollaNotificationGroupModel::synchronizeGroups()
{
    QMap<QVariant, NotificationGroup *> groupsByKey;
    QList<NotificationGroup *> next;
    QHash<NotificationGroup *, QList<LipstickNotification *>> members;
    if (populated() && m_sourceRole >= 0) {
        for (int row = 0; row < m_source->rowCount(); ++row) {
            auto *notification = notificationAt(row);
            if (!notification)
                continue;
            const QVariant key = groupKey(notification);
            NotificationGroup *group = nullptr;
            if (!key.isNull()) {
                group = groupsByKey.value(key, m_groupsByKey.value(key));
                if (!group)
                    group = new NotificationGroup(key);
                groupsByKey.insert(key, group);
            } else {
                for (auto *candidate : m_groups) {
                    if (candidate->memberCount() == 1 && candidate->contains(notification)) {
                        group = candidate;
                        break;
                    }
                }
                if (!group)
                    group = new NotificationGroup(QVariant());
            }
            if (!members.contains(group))
                next.append(group);
            members[group].append(notification);
        }
    }

    for (auto *group : next)
        group->setMembers(members.value(group));
    std::sort(next.begin(), next.end(), groupPrecedes);

    if (m_resetting) {
        m_groups.swap(next);
        m_groupsByKey.swap(groupsByKey);
        return;
    }

    const int previousCount = m_groups.size();
    for (int row = m_groups.size() - 1; row >= 0; --row) {
        if (members.contains(m_groups.at(row)))
            continue;
        beginRemoveRows(QModelIndex(), row, row);
        auto *group = m_groups.takeAt(row);
        endRemoveRows();
        delete group;
    }
    for (int row = 0; row < next.size(); ++row) {
        const int previousRow = m_groups.indexOf(next.at(row));
        if (previousRow < 0) {
            beginInsertRows(QModelIndex(), row, row);
            m_groups.insert(row, next.at(row));
            endInsertRows();
        } else if (previousRow != row) {
            beginMoveRows(QModelIndex(), previousRow, previousRow, QModelIndex(), row);
            m_groups.move(previousRow, row);
            endMoveRows();
        }
    }

    m_groupsByKey.swap(groupsByKey);
    if (previousCount != m_groups.size())
        emit itemCountChanged();
}
