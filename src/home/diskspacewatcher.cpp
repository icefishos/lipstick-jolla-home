// SPDX-License-Identifier: LGPL-2.1-only

#include "diskspacewatcher.h"

#include <QDBusConnection>
#include <QDebug>
#include <QLoggingCategory>
#include <QStorageInfo>
#include <QTimer>
#include <cerrno>
#include <lipsticknotification.h>
#include <mremoteaction.h>
#include <notificationmanager.h>
#include <sys/quota.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

Q_DECLARE_LOGGING_CATEGORY(lipstickLog)
using MajorMinorPair = QPair<quint32, quint32>;
Q_DECLARE_METATYPE(MajorMinorPair)

namespace {

QList<QString> watchedPaths{QStringLiteral("/"), QStringLiteral("/home")};
const char notificationCategory[] = "x-jolla.lipstick.diskspace";

}

DiskSpaceWatcher::DiskSpaceWatcher(QObject *parent)
    : QObject(parent)
    , m_notifications(NotificationManager::instance(true))
    , m_notificationId(0)
{
    if (!QDBusConnection::systemBus().connect(QStringLiteral("com.nokia.diskmonitor"),
            QStringLiteral("/com/nokia/diskmonitor/signal"), QStringLiteral("com.nokia.diskmonitor.signal"),
            QStringLiteral("disk_space_state_ind"), this, SLOT(handleDiskMonitorWarning(QString,int)))) {
        qCWarning(lipstickLog) << "Unable to connect to disk space monitor service";
    }
    if (!QDBusConnection::systemBus().connect(QString(), QStringLiteral("/"),
            QStringLiteral("com.system.quota.warning"), QStringLiteral("warning"),
            this, SLOT(handleQuotaWarning(quint32,quint64,quint32,quint32,quint32,quint64)))) {
        qCWarning(lipstickLog) << "Unable to connect to quota nld signal";
    }

    const auto previous = m_notifications->GetNotificationsByCategory(QLatin1String(notificationCategory)).notifications();
    for (const auto *notification : previous)
        m_notifications->CloseNotification(notification->id());

    connect(m_notifications, &NotificationManager::NotificationClosed, this,
            [this](uint id, uint reason) { notificationClosed(id, reason); });
    QTimer::singleShot(0, this, [this] { initializeQuota(); });
}

DiskSpaceWatcher::~DiskSpaceWatcher()
{
    m_notifications = nullptr;
}

void DiskSpaceWatcher::notificationClosed(uint id, uint)
{
    if (m_notificationId == id)
        m_notificationId = 0;
}

void DiskSpaceWatcher::handleDiskMonitorWarning(const QString &path, int state)
{
    updateState(path, state, DiskMonitor);
}

void DiskSpaceWatcher::handleQuotaWarning(quint32 quotaType, quint64 excessId, quint32 warningType,
                                         quint32 devMajor, quint32 devMinor, quint64)
{
    const QString path = m_devices.value(qMakePair(devMajor, devMinor));
    if (path.isEmpty() || quotaType != USRQUOTA || excessId != getuid())
        return;

    switch (warningType) {
    case QUOTA_NL_BHARDWARN:
    case QUOTA_NL_BSOFTLONGWARN:
    case QUOTA_NL_BSOFTWARN:
    case QUOTA_NL_BHARDBELOW:
        updateState(path, Warning, Quota);
        break;
    case QUOTA_NL_BSOFTBELOW:
        updateState(path, Normal, Quota);
        break;
    }
}

void DiskSpaceWatcher::updateState(const QString &path, int state, Cause cause)
{
    qCWarning(lipstickLog) << "Low disk space change on path:" << path << "state:"
                           << static_cast<State>(state) << "cause:" << cause;
    if (!m_warnings.contains(path)) {
        if (state > Normal)
            m_warnings.insert(path, cause);
    } else {
        const int current = m_warnings.value(path);
        if (state > Normal) {
            if (!(current & cause))
                m_warnings.insert(path, current | cause);
        } else if (current == cause) {
            m_warnings.remove(path);
        } else if (current & cause) {
            m_warnings.insert(path, current & ~cause);
        }
    }

    if (m_warnings.isEmpty())
        closeWarning();
    else
        showWarning();
}

void DiskSpaceWatcher::closeWarning()
{
    if (m_notificationId) {
        const uint id = m_notificationId;
        m_notificationId = 0;
        m_notifications->CloseNotification(id);
    }
}

void DiskSpaceWatcher::showWarning()
{
    if (m_notificationId)
        return;

    const QString summary = qtTrId("lipstick_jolla-low_disk_space_warning");
    const MRemoteAction action(QStringLiteral("com.jolla.settings"), QStringLiteral("/com/jolla/settings/ui"),
                               QStringLiteral("com.jolla.settings.ui"), QStringLiteral("showPage"),
                               QVariantList() << QStringLiteral("system_settings/system/storage"));
    QVariantHash hints;
    const QString defaultAction = QStringLiteral("default");
    hints.insert(LipstickNotification::HINT_CATEGORY, QLatin1String(notificationCategory));
    hints.insert(LipstickNotification::HINT_URGENCY, 2);
    hints.insert(LipstickNotification::HINT_USER_REMOVABLE, false);
    hints.insert(LipstickNotification::HINT_PREVIEW_SUMMARY, summary);
    {
        const QString key = QString::fromUtf8(LipstickNotification::HINT_REMOTE_ACTION_PREFIX) + defaultAction;
        hints.insert(key, action.toString());
    }

    QStringList actions;
    actions << defaultAction << QString();
    m_notificationId = m_notifications->Notify(m_notifications->systemApplicationName(), m_notificationId,
            QStringLiteral("icon-lock-warning"), summary, QString(), actions, hints, -1);
}

void DiskSpaceWatcher::checkQuota(const QString &path)
{
    const QStorageInfo storage(path);
    struct dqblk quota {};
    if (quotactl(QCMD(Q_GETQUOTA, USRQUOTA), storage.device().data(),
                 getuid(), reinterpret_cast<char *>(&quota)) < 0) {
        if (errno != ENOSYS && errno != ESRCH)
            qCWarning(lipstickLog) << "Error fetching quota information for" << path;
        return;
    }
    const quint64 blocks = quota.dqb_curspace / 1024;
    if ((quota.dqb_bsoftlimit && blocks >= quota.dqb_bsoftlimit)
            || (quota.dqb_bhardlimit && blocks >= quota.dqb_bhardlimit)) {
        updateState(path, Warning, Quota);
    }
}

[[gnu::always_inline]] inline void DiskSpaceWatcher::initializeQuota()
{
    for (const QString &path : watchedPaths) {
        checkQuota(path);
        const QStorageInfo storage(path);
        struct stat status {};
        QVariant deviceNumbers;
        if (stat(storage.device().data(), &status) >= 0) {
            deviceNumbers = QVariant::fromValue(qMakePair(quint32(major(status.st_rdev)),
                                                          quint32(minor(status.st_rdev))));
        }
        if (deviceNumbers.isValid()) {
            m_devices[deviceNumbers.value<MajorMinorPair>()] = path;
        } else {
            qCWarning(lipstickLog) << "Could not get dev numbers for" << path << "Can not react to quota changes!";
        }
    }
}
