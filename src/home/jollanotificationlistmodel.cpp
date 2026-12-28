#include "jollanotificationlistmodel.h"

#include <QDebug>
#include <QRegularExpression>
#include <lipsticknotification.h>
#include <notificationmanager.h>

JollaNotificationListModel::JollaNotificationListModel(QObject *parent)
    : NotificationListModel(parent)
{
}

JollaNotificationListModel::~JollaNotificationListModel() = default;

int JollaNotificationListModel::indexFor(LipstickNotification *notification)
{
    for (int i = 0; i < itemCount(); ++i) {
        auto *other = static_cast<LipstickNotification *>(get(i));
        if (notification->id() == other->id())
            continue;
        if (notification->priority() > other->priority())
            return i;
        if (notification->priority() == other->priority()) {
            if (notification->internalTimestamp() > other->internalTimestamp())
                return i;
            if (notification->internalTimestamp() == other->internalTimestamp()
                    && notification->id() > other->id())
                return i;
        }
    }
    return itemCount();
}

QList<uint> JollaNotificationListModel::filterIds() const
{
    return m_filterIds;
}

void JollaNotificationListModel::setFilterIds(const QList<uint> &ids)
{
    if (m_filterIds == ids)
        return;

    m_filterIds = ids;
    if (populated()) {
        QList<int> removedRows;
        QList<uint> addedIds = ids;
        for (int row = 0; row < itemCount(); ++row) {
            const uint id = static_cast<LipstickNotification *>(get(row))->id();
            if (!addedIds.removeOne(id))
                removedRows.append(row);
        }
        if (ids.isEmpty() || removedRows.size() + addedIds.size() >= itemCount()) {
            refreshModel();
        } else {
            for (auto row = removedRows.crbegin(); row != removedRows.crend(); ++row)
                removeItem(*row);
            for (auto id = addedIds.cbegin(); id != addedIds.cend(); ++id) {
                auto *notification = NotificationManager::instance(true)->notification(*id);
                if (notification && notificationShouldBeShown(notification))
                    insertItem(indexFor(notification), notification);
            }
        }
    }
    emit filterIdsChanged();
}

void JollaNotificationListModel::markAsDisplayed(const QVariantList &ids)
{
    const QVariantList entries = ids;
    for (const QVariant &entry : entries) {
        const uint id = entry.toUInt();
        if (id)
            NotificationListModel::markAsDisplayed(id);
    }
}

QVariantList JollaNotificationListModel::filters() const
{
    QVariantList result;
    for (const Filter &filter : m_filters) {
        result.append(QVariantMap{
            {QStringLiteral("property"), filter.property},
            {QStringLiteral("comparator"), filter.comparator},
            {QStringLiteral("value"), filter.value},
        });
    }
    return result;
}

void JollaNotificationListModel::setFilters(const QVariantList &filters)
{
    QList<Filter> parsed;
    for (const QVariant &entry : filters) {
        const QVariantMap map = qvariant_cast<QVariantMap>(entry);
        const QString property = map.value(QStringLiteral("property")).toString();
        const QString comparator = map.value(QStringLiteral("comparator")).toString();
        const QVariant value = map.value(QStringLiteral("value"));
        if (property.isEmpty() || comparator.isEmpty() || !value.isValid()) {
            qWarning() << "Invalid filter specified:" << entry;
            continue;
        }
        const QMetaObject &meta = LipstickNotification::staticMetaObject;
        parsed.append({property, comparator, value, meta.property(meta.indexOfProperty(property.toUtf8().constData()))});
    }
    m_filters = parsed;
    if (populated())
        refreshModel();
    emit filtersChanged();
}

bool JollaNotificationListModel::notificationShouldBeShown(LipstickNotification *notification)
{
    if (!NotificationListModel::notificationShouldBeShown(notification))
        return false;
    if (!m_filterIds.isEmpty() && !m_filterIds.contains(notification->id()))
        return false;

    const QList<Filter> filters = m_filters;
    for (const Filter &filter : filters) {
        QMetaProperty property = filter.metaProperty;
        if (!property.isReadable()) {
            const QMetaObject &meta = LipstickNotification::staticMetaObject;
            property = meta.property(meta.indexOfProperty(filter.property.toUtf8().constData()));
        }
        const QVariant value = property.read(notification);
        const QString &op = filter.comparator;
        if (op == QLatin1String("==")) {
            if (value != filter.value)
                return false;
        } else if (op == QLatin1String("!=")) {
            if (value == filter.value)
                return false;
        } else if (op == QLatin1String(">")) {
            if (!(value > filter.value))
                return false;
        } else if (op == QLatin1String(">=")) {
            if (!(value >= filter.value))
                return false;
        } else if (op == QLatin1String("<")) {
            if (!(value < filter.value))
                return false;
        } else if (op == QLatin1String("<=")) {
            if (!(value <= filter.value))
                return false;
        } else if (op == QLatin1String("match") || op == QLatin1String("!match")) {
            const bool matched = QRegularExpression(filter.value.toString()).match(value.toString()).hasMatch();
            if (matched != (op == QLatin1String("match")))
                return false;
        }
    }
    return true;
}
