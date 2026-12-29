// SPDX-License-Identifier: LGPL-2.1-only

#include "notificationgroup.h"

#include <QPointer>
#include <algorithm>
#include <limits>
#include <lipsticknotification.h>

namespace {

template<class Node>
[[gnu::noinline, gnu::optimize("no-ipa-sra")]]
Node *findMember(Node *begin, Node *end, LipstickNotification *const &member)
{
    return std::find_if(begin, end, [&member](auto &node) { return node.t() == member; });
}

int groupSequence = 0;

template<typename T>
void updateProperty(T &field, const T &value, NotificationGroup *group,
                    void (NotificationGroup::*changed)())
{
    if (field == value)
        return;

    field = value;
    (group->*changed)();
}

}

NotificationGroup::NotificationGroup(const QVariant &key)
    : m_key(key)
    , m_sequence(++groupSequence)
{
}

NotificationGroup::~NotificationGroup()
{
    const auto members = m_members;
    for (auto *member : members)
        disconnect(member, &QObject::destroyed, this, &NotificationGroup::memberDestroyed);
}

QList<QObject*> NotificationGroup::members() const
{
    QList<QObject*> result;
    for (auto *member : m_members)
        result.append(member);
    return result;
}

QList<uint> NotificationGroup::memberIds() const
{
    QList<uint> result;
    for (const auto *member : m_members)
        result.append(member->id());
    return result;
}

int NotificationGroup::memberCount() const
{
    return m_members.count();
}

uint NotificationGroup::latestNotificationId() const
{
    return m_latestNotificationId;
}

void NotificationGroup::addMembers(const QList<LipstickNotification *> &members)
{
    m_members.reserve(members.size());
    foreach (auto *member, members) {
        connect(member, &QObject::destroyed, this, &NotificationGroup::memberDestroyed);
        if (m_members.isEmpty()) {
            m_members.append(member);
        } else {
            const int row = memberInsertionRow(member, std::numeric_limits<int>::max());
            if (row <= m_members.size())
                m_members.insert(row, member);
            else
                m_members.append(member);
        }
        m_latestNotificationId = qMax(m_latestNotificationId, member->id());
    }
    updateProperties();
    emit membersChanged();
    emit memberIdsChanged();
    emit memberCountChanged();
}

bool NotificationGroup::contains(LipstickNotification *member) const
{
    return findMember(m_members.cbegin().i, m_members.cend().i, member) != m_members.cend().i;
}

int NotificationGroup::memberInsertionRow(LipstickNotification *member, int limit) const
{
    member->urgency();
    const int priority = member->priority();
    const quint64 timestamp = member->internalTimestamp();
    const uint id = member->id();
    const int end = qMin(m_members.size(), limit);
    for (int row = 0; row < end; ++row) {
        const uint existingId = m_members.at(row)->id();
        if (id == existingId)
            continue;
        if (priority > m_members.at(row)->priority()
                || (priority == m_members.at(row)->priority()
                    && (timestamp > m_members.at(row)->internalTimestamp()
                        || (timestamp == m_members.at(row)->internalTimestamp() && int(id) > int(existingId)))))
            return row;
    }
    return end;
}

void NotificationGroup::addMember(LipstickNotification *member)
{
    connect(member, &QObject::destroyed, this, &NotificationGroup::memberDestroyed);
    if (!m_members.isEmpty()) {
        const int row = memberInsertionRow(member, std::numeric_limits<int>::max());
        if (row <= m_members.size())
            m_members.insert(row, member);
        else
            m_members.append(member);
    } else {
        m_members.append(member);
    }

    m_latestNotificationId = qMax(m_latestNotificationId, member->id());
    updateProperties();
    emit membersChanged();
    emit memberIdsChanged();
    emit memberCountChanged();
}

[[gnu::always_inline]] inline uint NotificationGroup::maximumMemberId() const
{
    if (m_members.isEmpty())
        return 0;
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    uint id = (*it++)->id();
    for (; it != end; ++it)
        id = qMax(id, (*it)->id());
    return id;
}

void NotificationGroup::removeMember(LipstickNotification *member)
{
    const int row = m_members.indexOf(member);
    if (row == -1)
        return;

    m_members.removeAt(row);
    disconnect(member, &QObject::destroyed, this, &NotificationGroup::memberDestroyed);
    m_latestNotificationId = maximumMemberId();
    updateProperties();
    emit membersChanged();
    emit memberIdsChanged();
    emit memberCountChanged();
}

int NotificationGroup::sequence() const
{
    return m_sequence;
}

const QVariant &NotificationGroup::key() const
{
    return m_key;
}

bool NotificationGroup::additionChangesOrder(const QList<LipstickNotification *> &members,
                                             int &urgency, int &priority, quint64 &timestamp) const
{
    const int oldUrgency = m_urgency;
    const int oldPriority = m_priority;
    const quint64 oldTimestamp = m_timestamp;
    int newUrgency = oldUrgency;
    int newPriority = oldPriority;
    quint64 newTimestamp = oldTimestamp;
    Q_FOREACH (auto *member, members) {
        newUrgency = qMax(member->urgency(), newUrgency);
        newPriority = qMax(member->priority(), newPriority);
        newTimestamp = qMax(member->internalTimestamp(), newTimestamp);
    }
    urgency = newUrgency;
    priority = newPriority;
    timestamp = newTimestamp;
    return newTimestamp > oldTimestamp || newPriority > oldPriority || newUrgency > oldUrgency;
}

bool NotificationGroup::removalChangesOrder(const QList<LipstickNotification *> &members,
                                            int &urgency, int &priority, quint64 &timestamp) const
{
    const int oldUrgency = m_urgency;
    const int oldPriority = m_priority;
    const quint64 oldTimestamp = m_timestamp;
    int remainingUrgency = 0;
    int remainingPriority = 0;
    quint64 remainingTimestamp = 0;
    bool changed = true;
    foreach (auto *member, m_members) {
        if (findMember(members.cbegin().i, members.cend().i, member) != members.cend().i)
            continue;
        remainingUrgency = qMax(member->urgency(), remainingUrgency);
        remainingPriority = qMax(member->priority(), remainingPriority);
        remainingTimestamp = qMax(member->internalTimestamp(), remainingTimestamp);
        if (remainingUrgency == oldUrgency && remainingPriority == oldPriority
                && remainingTimestamp == oldTimestamp) {
            changed = false;
            break;
        }
    }
    urgency = remainingUrgency;
    priority = remainingPriority;
    timestamp = remainingTimestamp;
    return changed;
}

void NotificationGroup::removeMembers(const QList<LipstickNotification *> &members)
{
    const int previousCount = m_members.size();
    foreach (auto *member, members) {
        const int row = m_members.indexOf(member);
        if (row >= 0) {
            m_members.removeAt(row);
            disconnect(member, &QObject::destroyed, this, &NotificationGroup::memberDestroyed);
        }
    }

    if (previousCount != m_members.size()) {
        m_latestNotificationId = maximumMemberId();
        updateProperties();
        emit membersChanged();
        emit memberIdsChanged();
        emit memberCountChanged();
    }
}

void NotificationGroup::clearMembers()
{
    Q_FOREACH (auto *member, m_members)
        disconnect(member, &QObject::destroyed, this, &NotificationGroup::memberDestroyed);

    m_members.clear();
    m_latestNotificationId = 0;
    emit membersChanged();
    emit memberIdsChanged();
    emit memberCountChanged();
}

void NotificationGroup::memberDestroyed(QObject *member)
{
    auto *notification = static_cast<LipstickNotification *>(member);
    if (Q_UNLIKELY(findMember(m_members.cbegin().i, m_members.cend().i, notification) != m_members.cend().i))
        removeMember(notification);
}

void NotificationGroup::removeRequested()
{
    QList<QPointer<LipstickNotification>> members;
    for (auto *member : m_members)
        members.append(member);
    for (const auto &member : members) {
        if (member)
            emit member->removeRequested();
    }
}

[[gnu::noinline]]
uint NotificationGroup::aggregateId() const
{
    return m_members.size() == 1 ? m_members.first()->id() : 0;
}

[[gnu::noinline]]
int NotificationGroup::aggregateExpireTimeout() const
{
    if (m_members.isEmpty())
        return 0;
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    int result = (*it++)->expireTimeout();
    for (; it != end; ++it)
        result = qMax((*it)->expireTimeout(), result);
    return result;
}

[[gnu::noinline]]
quint64 NotificationGroup::aggregateTimestamp() const
{
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    if (it == end)
        return 0;
    quint64 result = (*it++)->internalTimestamp();
    for (; it != end; ++it)
        result = qMax(result, (*it)->internalTimestamp());
    return result;
}

[[gnu::noinline]]
int NotificationGroup::aggregateUrgency() const
{
    if (m_members.isEmpty())
        return 0;
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    int result = (*it++)->urgency();
    for (; it != end; ++it)
        result = qMax((*it)->urgency(), result);
    return result;
}

[[gnu::noinline]]
int NotificationGroup::aggregatePriority() const
{
    if (m_members.isEmpty())
        return 0;
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    int result = (*it++)->priority();
    for (; it != end; ++it)
        result = qMax((*it)->priority(), result);
    return result;
}

[[gnu::noinline]]
int NotificationGroup::aggregateItemCount() const
{
    int count = 0;
    foreach (const auto *member, m_members)
        count += qMax(1, member->itemCount());
    return count;
}

[[gnu::noinline]]
bool NotificationGroup::allMembersRemovable() const
{
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    if (it == end)
        return false;
    const bool removable = (*it++)->isUserRemovable();
    for (; it != end; ++it) {
        if ((*it)->isUserRemovable() != removable)
            return false;
    }
    return removable;
}

[[gnu::noinline]]
bool NotificationGroup::anyMemberRemovable() const
{
    for (const auto *member : m_members) {
        if (member->isUserRemovable())
            return true;
    }
    return false;
}

template<class T>
[[gnu::noinline]]
T NotificationGroup::commonMemberProperty(T (LipstickNotification::*getter)() const, T fallback) const
{
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    if (it == end)
        return fallback;

    const T value = ((*it++)->*getter)();
    for (; it != end; ++it) {
        if (!(((*it)->*getter)() == value))
            return fallback;
    }
    return value;
}

[[gnu::noinline]]
QString NotificationGroup::aggregateAppName() const
{
    return commonMemberProperty(&LipstickNotification::appName, QString());
}

[[gnu::noinline]]
QString NotificationGroup::aggregateSummary() const
{
    return commonMemberProperty(&LipstickNotification::summary, QString());
}

[[gnu::noinline]]
QString NotificationGroup::aggregateBody() const
{
    return commonMemberProperty(&LipstickNotification::body, QString());
}

[[gnu::noinline]]
QString NotificationGroup::aggregatePreviewSummary() const
{
    return commonMemberProperty(&LipstickNotification::previewSummary, QString());
}

[[gnu::noinline]]
QString NotificationGroup::aggregatePreviewBody() const
{
    return commonMemberProperty(&LipstickNotification::previewBody, QString());
}

[[gnu::noinline]]
QString NotificationGroup::aggregateCategory() const
{
    return commonMemberProperty(&LipstickNotification::category, QString());
}

[[gnu::noinline]]
QString NotificationGroup::aggregateAppIcon() const
{
    QString empty;
    for (const auto *member : m_members) {
        const QString value = member->appIcon();
        if (value != empty)
            return value;
    }
    return empty;
}

[[gnu::noinline]]
QString NotificationGroup::aggregateColor() const
{
    QString empty;
    for (const auto *member : m_members) {
        const QString value = member->color();
        if (value != empty)
            return value;
    }
    return empty;
}

[[gnu::noinline]]
QStringList NotificationGroup::aggregateActions() const
{
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    if (it == end)
        return {};

    const QStringList actions = (*it++)->actions();
    for (; it != end; ++it) {
        if (!((*it)->actions() == actions))
            return {};
    }
    return actions;
}

[[gnu::noinline]]
QVariantList NotificationGroup::aggregateRemoteActions() const
{
    return commonRemoteActions(&LipstickNotification::remoteActions);
}

[[gnu::noinline]]
QVariantList NotificationGroup::commonRemoteActions(QVariantList (LipstickNotification::*getter)() const) const
{
    auto it = m_members.cbegin();
    const auto end = m_members.cend();
    if (it == end)
        return {};

    QVariantList actions = ((*it++)->*getter)();
    for (; it != end; ++it) {
        const QVariantList available = ((*it)->*getter)();
        for (auto action = actions.begin(); action != actions.end();) {
            if (available.contains(*action))
                ++action;
            else
                action = actions.erase(action);
        }
    }
    return actions;
}

void NotificationGroup::updateProperties()
{
    updateProperty(m_appName, aggregateAppName(), this, &NotificationGroup::appNameChanged);
    updateProperty(m_id, aggregateId(), this, &NotificationGroup::idChanged);
    updateProperty(m_appIcon, aggregateAppIcon(), this, &NotificationGroup::appIconChanged);
    updateProperty(m_color, aggregateColor(), this, &NotificationGroup::colorChanged);
    updateProperty(m_summary, aggregateSummary(), this, &NotificationGroup::summaryChanged);
    updateProperty(m_body, aggregateBody(), this, &NotificationGroup::bodyChanged);
    updateProperty(m_actions, aggregateActions(), this, &NotificationGroup::actionsChanged);
    updateProperty(m_expireTimeout, aggregateExpireTimeout(), this, &NotificationGroup::expireTimeoutChanged);
    updateProperty(m_timestamp, aggregateTimestamp(), this, &NotificationGroup::timestampChanged);
    updateProperty(m_previewSummary, aggregatePreviewSummary(), this, &NotificationGroup::previewSummaryChanged);
    updateProperty(m_previewBody, aggregatePreviewBody(), this, &NotificationGroup::previewBodyChanged);
    updateProperty(m_urgency, aggregateUrgency(), this, &NotificationGroup::urgencyChanged);
    updateProperty(m_itemCount, aggregateItemCount(), this, &NotificationGroup::itemCountChanged);
    updateProperty(m_priority, aggregatePriority(), this, &NotificationGroup::priorityChanged);
    updateProperty(m_category, aggregateCategory(), this, &NotificationGroup::categoryChanged);
    updateProperty(m_userRemovable, allMembersRemovable(), this, &NotificationGroup::userRemovableChanged);
    updateProperty(m_hasUserRemovableMembers, anyMemberRemovable(), this, &NotificationGroup::hasUserRemovableMembersChanged);
    updateProperty(m_remoteActions, aggregateRemoteActions(), this, &NotificationGroup::remoteActionsChanged);
}

template void QList<LipstickNotification *>::detach_helper(int);
