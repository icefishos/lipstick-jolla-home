// SPDX-License-Identifier: LGPL-2.1-only

#include "jollanotificationlistmodel.h"

#include <QDebug>
#include <QRegularExpression>
#include <lipsticknotification.h>
#include <notificationmanager.h>

#include <algorithm>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0) && Q_PROCESSOR_WORDSIZE == 4
namespace {

[[gnu::noinline]]
const uint *findFilterId(const uint *begin, const uint *end, const uint &id)
{
    return std::find(begin, end, id);
}

}
#endif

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
        const int count = itemCount();
        for (int row = 0; row < count; ++row) {
            const uint id = static_cast<LipstickNotification *>(get(row))->id();
            if (!addedIds.removeAll(id))
                removedRows.append(row);
        }
        if (removedRows.size() + addedIds.size() >= count) {
            refreshModel();
        } else {
            while (!removedRows.isEmpty())
                removeItem(removedRows.takeLast());
            Q_FOREACH (uint id, addedIds) {
                auto *notification = NotificationManager::instance(true)->notification(id);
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
    auto it = m_filters.cbegin();
    const auto end = m_filters.cend();
    for (; it != end; ++it) {
        QVariantMap map;
        map.insert("property", it->property);
        map.insert("comparator", it->comparator);
        map.insert("value", it->value);
        result.append(map);
    }
    return result;
}

[[gnu::noinline]]
JollaNotificationListModel::Filter::Filter(const QString &property, const QString &comparator,
                                           const QVariant &value)
    : property(property), comparator(comparator), value(value)
{
}

[[gnu::noinline]]
bool JollaNotificationListModel::Filter::operator==(const Filter &other) const
{
    return property == other.property && comparator == other.comparator && value == other.value;
}

void JollaNotificationListModel::setFilters(const QVariantList &filters)
{
    QList<Filter> parsed;
    foreach (const QVariant &entry, filters) {
        const QVariantMap map = qvariant_cast<QVariantMap>(entry);
        if (!map.contains("property") || !map.contains("comparator") || !map.contains("value")) {
            qWarning() << "Invalid filter specified:" << map;
            continue;
        }
        const QString property = map.value("property").value<QString>();
        const QString comparator = map.value("comparator").value<QString>();
        const QVariant value = map.value("value");
        parsed.append(Filter(property, comparator, value));
    }
    if (m_filters == parsed)
        return;

    m_filters = parsed;
    if (populated())
        refreshModel();
    emit filtersChanged();
}

[[gnu::noinline]]
QVariant JollaNotificationListModel::Filter::read(LipstickNotification *notification) const
{
    if (!metaProperty.isReadable()) {
        const QMetaObject &meta = LipstickNotification::staticMetaObject;
        metaProperty = meta.property(meta.indexOfProperty(property.toUtf8().constData()));
    }
    return metaProperty.isReadable() ? metaProperty.read(notification) : QVariant();
}

[[gnu::optimize("no-inline-functions")]]
bool JollaNotificationListModel::notificationShouldBeShown(LipstickNotification *notification)
{
    if (!NotificationListModel::notificationShouldBeShown(notification))
        return false;
    if (!m_filterIds.isEmpty()) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0) && Q_PROCESSOR_WORDSIZE == 4
        // Qt 5 uses array-compatible storage for uint on 32-bit targets.
        const auto *begin = reinterpret_cast<const uint *>(m_filterIds.cbegin().i);
        const auto *end = reinterpret_cast<const uint *>(m_filterIds.cend().i);
        if (findFilterId(begin, end, notification->id()) == end)
#else
        if (!m_filterIds.contains(notification->id()))
#endif
            return false;
    }

    foreach (const Filter &filter, m_filters) {
        const QVariant value = filter.read(notification);
        const QString &op = filter.comparator;
        if (op == QStringLiteral("==")) {
            if (value != filter.value)
                return false;
        } else if (op == QStringLiteral("!=")) {
            if (value == filter.value)
                return false;
        } else if (op == QStringLiteral(">")) {
            if (!(value > filter.value))
                return false;
        } else if (op == QStringLiteral(">=")) {
            if (!(value >= filter.value))
                return false;
        } else if (op == QStringLiteral("<")) {
            if (!(value < filter.value))
                return false;
        } else if (op == QStringLiteral("<=")) {
            if (!(value <= filter.value))
                return false;
        } else if (op == QStringLiteral("match")) {
            const QRegularExpression expression(filter.value.toString());
            if (!expression.match(value.toString()).hasMatch())
                return false;
        } else if (op == QStringLiteral("!match")) {
            const QRegularExpression expression(filter.value.toString());
            if (expression.match(value.toString()).hasMatch())
                return false;
        }
    }
    return true;
}
