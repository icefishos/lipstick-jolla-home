// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <QVariant>

class LipstickNotification;

class NotificationGroup : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int memberCount READ memberCount NOTIFY memberCountChanged)
    Q_PROPERTY(QList<QObject*> members READ members NOTIFY membersChanged)
    Q_PROPERTY(QList<uint> memberIds READ memberIds NOTIFY memberIdsChanged)
    Q_PROPERTY(QString appName READ appName NOTIFY appNameChanged)
    Q_PROPERTY(uint id READ id NOTIFY idChanged)
    Q_PROPERTY(QString appIcon READ appIcon NOTIFY appIconChanged)
    Q_PROPERTY(QString color READ color NOTIFY colorChanged)
    Q_PROPERTY(QString summary READ summary NOTIFY summaryChanged)
    Q_PROPERTY(QString body READ body NOTIFY bodyChanged)
    Q_PROPERTY(QStringList actions READ actions NOTIFY actionsChanged)
    Q_PROPERTY(int expireTimeout READ expireTimeout NOTIFY expireTimeoutChanged)
    Q_PROPERTY(QDateTime timestamp READ timestamp NOTIFY timestampChanged)
    Q_PROPERTY(QString previewSummary READ previewSummary NOTIFY previewSummaryChanged)
    Q_PROPERTY(QString previewBody READ previewBody NOTIFY previewBodyChanged)
    Q_PROPERTY(int urgency READ urgency NOTIFY urgencyChanged)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemCountChanged)
    Q_PROPERTY(int priority READ priority NOTIFY priorityChanged)
    Q_PROPERTY(QString category READ category NOTIFY categoryChanged)
    Q_PROPERTY(bool userRemovable READ userRemovable NOTIFY userRemovableChanged)
    Q_PROPERTY(bool hasUserRemovableMembers READ hasUserRemovableMembers NOTIFY hasUserRemovableMembersChanged)
    Q_PROPERTY(QVariantList remoteActions READ remoteActions NOTIFY remoteActionsChanged)

public:
    explicit NotificationGroup(const QVariant &key);
    ~NotificationGroup() override;

    const QVariant &key() const;
    int sequence() const;
    uint latestNotificationId() const;
    quint64 timestampMilliseconds() const { return m_timestamp; }

    void addMembers(const QList<LipstickNotification *> &members);
    bool contains(LipstickNotification *member) const;
    void addMember(LipstickNotification *member);
    void removeMembers(const QList<LipstickNotification *> &members);
    void clearMembers();
    bool additionChangesOrder(const QList<LipstickNotification *> &members,
                              int &urgency, int &priority, quint64 &timestamp) const;
    bool removalChangesOrder(const QList<LipstickNotification *> &members,
                             int &urgency, int &priority, quint64 &timestamp) const;
    int memberCount() const;
    QList<QObject*> members() const;
    QList<uint> memberIds() const;
    QString appName() const { return m_appName; }
    uint id() const { return m_id; }
    QString appIcon() const { return m_appIcon; }
    QString color() const { return m_color; }
    QString summary() const { return m_summary; }
    QString body() const { return m_body; }
    QStringList actions() const { return m_actions; }
    int expireTimeout() const { return m_expireTimeout; }
    QDateTime timestamp() const { return QDateTime::fromMSecsSinceEpoch(m_timestamp); }
    QString previewSummary() const { return m_previewSummary; }
    QString previewBody() const { return m_previewBody; }
    int urgency() const { return m_urgency; }
    int itemCount() const { return m_itemCount; }
    int priority() const { return m_priority; }
    QString category() const { return m_category; }
    bool userRemovable() const { return m_userRemovable; }
    bool hasUserRemovableMembers() const { return m_hasUserRemovableMembers; }
    QVariantList remoteActions() const { return m_remoteActions; }

    Q_INVOKABLE void removeRequested();

signals:
    void memberCountChanged();
    void membersChanged();
    void memberIdsChanged();
    void appNameChanged();
    void idChanged();
    void appIconChanged();
    void colorChanged();
    void summaryChanged();
    void bodyChanged();
    void actionsChanged();
    void expireTimeoutChanged();
    void timestampChanged();
    void previewSummaryChanged();
    void previewBodyChanged();
    void urgencyChanged();
    void itemCountChanged();
    void priorityChanged();
    void categoryChanged();
    void userRemovableChanged();
    void hasUserRemovableMembersChanged();
    void remoteActionsChanged();

private slots:
    void memberDestroyed(QObject *member);

private:
    int memberInsertionRow(LipstickNotification *member, int limit) const;
    template<class T>
    T commonMemberProperty(T (LipstickNotification::*getter)() const, T fallback) const;
    QString aggregateAppName() const;
    QString aggregateAppIcon() const;
    QString aggregateColor() const;
    QString aggregateSummary() const;
    QString aggregateBody() const;
    QString aggregatePreviewSummary() const;
    QString aggregatePreviewBody() const;
    QString aggregateCategory() const;
    QStringList aggregateActions() const;
    QVariantList aggregateRemoteActions() const;
    QVariantList commonRemoteActions(QVariantList (LipstickNotification::*getter)() const) const;
    uint aggregateId() const;
    int aggregateExpireTimeout() const;
    quint64 aggregateTimestamp() const;
    int aggregateUrgency() const;
    int aggregatePriority() const;
    int aggregateItemCount() const;
    bool allMembersRemovable() const;
    bool anyMemberRemovable() const;
    void removeMember(LipstickNotification *member);
    uint maximumMemberId() const;
    friend class JollaNotificationGroupModel;
    void updateProperties();

    QVariant m_key;
    QList<LipstickNotification *> m_members;
    int m_sequence;
    uint m_latestNotificationId = 0;
    QString m_appName;
    uint m_id = 0;
    QString m_appIcon;
    QString m_color;
    QString m_summary;
    QString m_body;
    QStringList m_actions;
    int m_expireTimeout = 0;
    quint64 m_timestamp = 0;
    QString m_previewSummary;
    QString m_previewBody;
    int m_urgency = 0;
    int m_itemCount = 0;
    int m_priority = 0;
    QString m_category;
    bool m_userRemovable = false;
    bool m_hasUserRemovableMembers = false;
    QVariantList m_remoteActions;
};

extern template __attribute__((noinline)) int qRegisterNormalizedMetaType<QList<QObject *>>(
        const QByteArray &, QList<QObject *> *, QtPrivate::MetaTypeDefinedHelper<QList<QObject *>, true>::DefinedType);

extern template __attribute__((noinline)) int qRegisterNormalizedMetaType<QList<uint>>(
        const QByteArray &, QList<uint> *, QtPrivate::MetaTypeDefinedHelper<QList<uint>, true>::DefinedType);
