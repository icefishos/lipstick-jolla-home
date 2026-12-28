// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QSharedPointer>
#include <QUrl>

class QQuickItemGrabResult;

class WindowCache : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QQuickItem *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QUrl location READ location NOTIFY locationChanged)
    Q_PROPERTY(QString applicationId READ applicationId WRITE setApplicationId NOTIFY applicationIdChanged)
    Q_PROPERTY(Qt::ScreenOrientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)

public:
    explicit WindowCache(QObject *parent = nullptr);
    ~WindowCache() override;

    QQuickItem *source() const;
    void setSource(QQuickItem *source);
    QUrl location() const;
    QString applicationId() const;
    void setApplicationId(const QString &applicationId);
    Qt::ScreenOrientation orientation() const;
    void setOrientation(Qt::ScreenOrientation orientation);
    Q_INVOKABLE void updateCache();

signals:
    void sourceChanged();
    void locationChanged();
    void applicationIdChanged();
    void orientationChanged();

private:
    void updateLocation();
    void saveGrab();

    QPointer<QQuickItem> m_source;
    QSharedPointer<QQuickItemGrabResult> m_grab;
    QString m_path;
    QString m_alternatePath;
    QString m_applicationId;
    Qt::ScreenOrientation m_orientation = Qt::PortraitOrientation;
    bool m_cached = false;
    bool m_alternateCached = false;
};
