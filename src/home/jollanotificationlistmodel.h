// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QMetaProperty>
#include <QVariant>
#include <notificationlistmodel.h>

class JollaNotificationListModel : public NotificationListModel
{
    Q_OBJECT
    Q_PROPERTY(QList<uint> filterIds READ filterIds WRITE setFilterIds NOTIFY filterIdsChanged)
    Q_PROPERTY(QVariantList filters READ filters WRITE setFilters NOTIFY filtersChanged)

public:
    explicit JollaNotificationListModel(QObject *parent = nullptr);
    ~JollaNotificationListModel() override = default;

    QList<uint> filterIds() const;
    void setFilterIds(const QList<uint> &ids);
    QVariantList filters() const;
    void setFilters(const QVariantList &filters);

    Q_INVOKABLE void markAsDisplayed(const QVariantList &ids);

signals:
    void filterIdsChanged();
    void filtersChanged();

protected:
    bool notificationShouldBeShown(LipstickNotification *notification) override;
    int indexFor(LipstickNotification *notification) override;

private:
    struct Filter {
        Filter(const QString &property, const QString &comparator, const QVariant &value);
        bool operator==(const Filter &other) const;
        QVariant read(LipstickNotification *notification) const;

        QString property;
        QString comparator;
        QVariant value;
        mutable QMetaProperty metaProperty;
    };

    QList<uint> m_filterIds;
    QList<Filter> m_filters;
};
