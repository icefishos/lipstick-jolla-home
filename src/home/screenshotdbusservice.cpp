// SPDX-License-Identifier: LGPL-2.1-only

#include "screenshotdbusservice.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <homeapplication.h>
#include <lipsticknotification.h>
#include <notificationmanager.h>

namespace {

void notifyScreenshotDenied()
{
    NotificationManager *manager = NotificationManager::instance(true);
    QVariantHash hints;
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);
    hints.insert(LipstickNotification::HINT_URGENCY, 2);
    manager->Notify(manager->systemApplicationName(), 0, "icon-system-warning", QString(),
                    qtTrId("lipstick-jolla-home-screenshot_denied_due_to_security_policy"),
                    QStringList(), hints, -1);
}

}

ScreenshotDBusService::ScreenshotDBusService(QObject *parent)
    : QObject(parent)
{
    m_screenshotPolicy.setPolicyType(Sailfish::PolicyValue::ScreenshotEnabled);
    if (!QDBusConnection::sessionBus().registerObject(
            QStringLiteral("/org/nemomobile/lipstick/screenshot"),
            QStringLiteral("org.nemomobile.lipstick"), this, QDBusConnection::ExportAllSlots)) {
        qWarning() << "Failed to register screenshot object";
        return;
    }
    if (!QDBusConnection::sessionBus().registerService(QStringLiteral("org.nemomobile.lipstick")))
        qWarning() << "Failed to register lipstick service for screenshot";
}

ScreenshotDBusService::~ScreenshotDBusService()
{
}

bool ScreenshotDBusService::callerAllowed(uint &pid) const
{
    if (!calledFromDBus())
        return true;

    const QDBusReply<uint> reply = connection().interface()->servicePid(message().service());
    pid = reply.value();
    if (!reply.isValid() || !pid)
        return false;

    const QFileInfo process(QStringLiteral("/proc/%1").arg(pid));
    return process.group() == QLatin1String("privileged") || process.owner() == QLatin1String("root");
}

void ScreenshotDBusService::saveScreenshot(const QString &path)
{
    uint pid = 0;
    if (!callerAllowed(pid)) {
        sendErrorReply(QDBusError::AccessDenied, QString("PID %1 is not in privileged group").arg(pid));
        notifyScreenshotDenied();
        return;
    }

    if (!m_screenshotPolicy.value().toBool()) {
        qWarning() << "Screenshot requested over D-Bus but policy disallowed";
        if (calledFromDBus())
            sendErrorReply(QDBusError::AccessDenied, QStringLiteral("Screenshot not allowed by policy"));
        notifyScreenshotDenied();
        return;
    }

    QString destination = path;
    if (destination.isEmpty()) {
        destination = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + '/'
                + QLocale::c().toString(QDateTime::currentDateTime(), QLatin1String("yyyyMMddhhmmss"))
                + QLatin1String(".png");
    } else {
        QString error;
        if (!path.endsWith(QStringLiteral(".png")) && !path.endsWith(QStringLiteral(".jpg"))) {
            error = QStringLiteral(".png/.jpg suffix not included");
        } else {
            const QStringList parts = path.split('/');
            for (const QString &part : parts) {
                if (part.startsWith(QStringLiteral("."))) {
                    error = QStringLiteral("path includes hidden part or '..'");
                    break;
                }
            }
        }

        if (error.isEmpty()) {
            const QString home = QFileInfo(QDir::homePath()).canonicalFilePath();
            const QFileInfo target(QDir(home).absoluteFilePath(path));
            const QString parent = QFileInfo(target.absolutePath()).canonicalFilePath();
            if (home.isEmpty() || (parent != home && !parent.startsWith(home + '/')))
                error = QStringLiteral("path must be under home directory");
            else if (target.exists() || target.isSymLink())
                error = QStringLiteral("File exists");
            else
                destination = target.absoluteFilePath();
        }

        if (!error.isEmpty()) {
            if (calledFromDBus())
                sendErrorReply(QDBusError::Failed, QStringLiteral("File path for screenshot not accepted: ") + error);
            return;
        }
    }

    HomeApplication::instance()->takeScreenshot(destination);
    const QString body = qtTrId("lipstick_jolla-screenshot_captured");
    QVariantHash hints;
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);
    hints.insert(LipstickNotification::HINT_URGENCY, 2);
    NotificationManager *manager = NotificationManager::instance(false);
    manager->Notify(manager->systemApplicationName(), 0, "icon-lock-information", QString(),
                    body, QStringList(), hints, -1);
}
