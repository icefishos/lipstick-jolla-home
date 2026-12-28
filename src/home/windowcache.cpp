// SPDX-License-Identifier: LGPL-2.1-only

#include "windowcache.h"

#include <QDir>
#include <QFileInfo>
#include <QQuickItemGrabResult>
#include <QStandardPaths>

WindowCache::WindowCache(QObject *parent)
    : QObject(parent)
{
}

WindowCache::~WindowCache()
{
    saveGrab();
}

QQuickItem *WindowCache::source() const
{
    return m_source.data();
}

void WindowCache::setSource(QQuickItem *source)
{
    if (m_source == source)
        return;

    m_source = source;
    emit sourceChanged();
}

QUrl WindowCache::location() const
{
    if (m_cached)
        return QUrl::fromLocalFile(m_path);
    if (m_alternateCached)
        return QUrl::fromLocalFile(m_alternatePath);
    return QUrl();
}

QString WindowCache::applicationId() const
{
    return m_applicationId;
}

void WindowCache::setApplicationId(const QString &applicationId)
{
    if (m_applicationId == applicationId)
        return;

    m_applicationId = applicationId;
    emit applicationIdChanged();
    updateLocation();
}

Qt::ScreenOrientation WindowCache::orientation() const
{
    return m_orientation;
}

void WindowCache::setOrientation(Qt::ScreenOrientation orientation)
{
    if (m_orientation != orientation && orientation != Qt::PrimaryOrientation) {
        m_orientation = orientation;
        emit orientationChanged();
        updateLocation();
    }
}

void WindowCache::updateLocation()
{
    const QString oldLocation = m_cached ? m_path : m_alternateCached ? m_alternatePath : QString();
    if (m_applicationId.isEmpty()) {
        m_path = QString();
        m_alternatePath = QString();
    } else {
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        m_path = cache + QStringLiteral("/cached-windows/portrait/") + m_applicationId + QStringLiteral(".jpg");
        m_alternatePath = cache + QStringLiteral("/cached-windows/landscape/") + m_applicationId + QStringLiteral(".jpg");
        if (m_orientation & (Qt::LandscapeOrientation | Qt::InvertedLandscapeOrientation))
            m_path.swap(m_alternatePath);
    }

    m_cached = !m_path.isEmpty() && QFile::exists(m_path);
    m_alternateCached = !m_alternatePath.isEmpty() && QFile::exists(m_alternatePath);
    const QString newLocation = m_cached ? m_path : m_alternateCached ? m_alternatePath : QString();
    if (oldLocation != newLocation)
        emit locationChanged();
}

void WindowCache::updateCache()
{
    if (m_grab || !m_source)
        return;

    m_grab = m_source->grabToImage();
    if (m_grab)
        connect(m_grab.data(), &QQuickItemGrabResult::ready, this, &WindowCache::saveGrab);
}

void WindowCache::saveGrab()
{
    if (m_source && m_grab && !m_path.isEmpty()) {
        QFileInfo(m_path).dir().mkpath(QStringLiteral("."));
        m_grab->saveToFile(m_path);
        if (!m_cached && QFile::exists(m_path)) {
            m_cached = true;
            emit locationChanged();
        }
    }
    m_grab.clear();
}
