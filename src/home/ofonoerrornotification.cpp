// SPDX-License-Identifier: LGPL-2.1-only

#include "ofonoerrornotification.h"

#include <mdconfitem.h>
#include <notification.h>
#include <qofonoextmodemmanager.h>

namespace {

const char errorCategory[] = "x-jolla.lipstick.ofono.error";

}

OfonoErrorNotification::OfonoErrorNotification(QObject *parent)
    : QObject(parent)
{
    const MDConfItem enabled(QStringLiteral("/desktop/lipstick-jolla-home/ofono_error_notification"));
    if (enabled.value(false).toBool()) {
        m_manager = QOfonoExtModemManager::instance();

        connect(m_manager.data(), &QOfonoExtModemManager::validChanged, m_manager.data(), [this] {
            if (m_manager->valid() && !m_manager->errorCount()) {
                QList<QObject *> notifications = Notification::notifications();
                for (QObject *object : notifications) {
                    auto *notification = static_cast<Notification *>(object);
                    if (notification && notification->category() == errorCategory) {
                        notifications.removeOne(notification);
                        notification->close();
                        notification->deleteLater();
                        break;
                    }
                }
                qDeleteAll(notifications);
            }
        }, Qt::DirectConnection);

        connect(m_manager.data(), &QOfonoExtModemManager::modemError, m_manager.data(),
                [this](const QString modemPath, const QString errorId, const QString errorMessage) {
            QList<QObject *> notifications = Notification::notifications();
            Notification *warning = nullptr;
            for (QObject *object : notifications) {
                auto *notification = static_cast<Notification *>(object);
                if (notification && notification->category() == errorCategory) {
                    notifications.removeOne(notification);
                    warning = notification;
                    break;
                }
            }
            qDeleteAll(notifications);
            if (!warning)
                warning = new Notification;

            warning->setAppName(qtTrId("lipstick_jolla_notification-warnings_group"));
            warning->setCategory(errorCategory);
            warning->setSummary(qtTrId("lipstick_jolla_notifications-cellular_error_occured"));
            warning->setBody(qtTrId("lipstick_jolla_notifications-cellular_error_info")
                    .arg(modemPath, errorId, errorMessage, QString::number(m_manager->errorCount())));
            warning->publish();
            warning->deleteLater();
        }, Qt::DirectConnection);
    }
}
