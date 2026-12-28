// SPDX-License-Identifier: LGPL-2.1-only

#include "usbmodeagent.h"

#include <QDebug>
#include <QGuiApplication>
#include <QMap>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QScreen>
#include <QTimerEvent>
#include <closeeventeater.h>
#include <homeapplication.h>
#include <homewindow.h>
#include <lipsticknotification.h>
#include <lipstickqmlpath.h>
#include <notificationmanager.h>
#include <qusbmoded.h>

namespace {

QMap<QString, const char *> errorMessages;

}

struct USBModeAgent::Private
{
    explicit Private(USBModeAgent *agent);
    ~Private();

    USBModeAgent *owner;
    USBModeSelector *selector = nullptr;
    HomeWindow *window = nullptr;
    uint notificationId = 0;
    int timerId = 0;
    int interval = 0;
};

USBModeAgent::Private::Private(USBModeAgent *agent)
    : owner(agent)
{
}

USBModeAgent::Private::~Private() = default;

USBModeAgent::USBModeAgent(HomeApplication *application)
    : QObject(application)
    , d(new Private(this))
{
    if (errorMessages.isEmpty()) {
        errorMessages.insert("data_in_use", "qtn_usb_filessystem_inuse");
        errorMessages.insert("mount_failed", "qtn_usb_mount_failed");
    }

    d->selector = qvariant_cast<USBModeSelector *>(
            application->engine()->rootContext()->contextProperty("usbModeSelector"));
    connect(d->selector, &USBModeSelector::windowVisibleChanged,
            this, &USBModeAgent::updateWindowVisibility);
    connect(d->selector, &USBModeSelector::showNotification,
            this, &USBModeAgent::showNotification);
    connect(NotificationManager::instance(), &NotificationManager::NotificationClosed,
            this, &USBModeAgent::notificationClosed);
    connect(d->selector, &USBModeSelector::preparingModeChanged,
            this, &USBModeAgent::preparingModeChanged);
    connect(d->selector, &USBModeSelector::showError,
            this, &USBModeAgent::showError);
}

USBModeAgent::~USBModeAgent()
{
    delete d;
}

bool USBModeAgent::windowVisible() const
{
    return d->window && d->window->isVisible();
}

void USBModeAgent::setWindowVisible(bool visible)
{
    d->selector->setWindowVisible(visible);
}

void USBModeAgent::setMode(const QString &mode)
{
    d->selector->setMode(mode);
}

void USBModeAgent::updateWindowVisibility()
{
    if (d->selector->windowVisible()) {
        if (!d->window) {
            d->window = new HomeWindow;
            d->window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
            d->window->setCategory(QString::fromLatin1("dialog"));
            d->window->setWindowTitle("USB Mode");
            d->window->setContextProperty("initialSize", QGuiApplication::primaryScreen()->size());
            d->window->setContextProperty("usbModeAgent", this);
            d->window->setContextProperty("USBMode", d->selector->getUsbModed());
            d->window->setSource(QmlPath::to("connectivity/USBModeSelector.qml"));
            d->window->installEventFilter(new CloseEventEater(this));

            if (d->window->hasErrors()) {
                qDebug() << "Errors while loading USBModeSelector.qml:" << d->window->errors();
                delete d->window;
                d->window = nullptr;
                return;
            }

            connect(d->window, &HomeWindow::visibleChanged, d->selector, &USBModeSelector::setWindowVisible);
        }
        if (!d->window->isVisible()) {
            d->window->show();
            emit windowVisibleChanged();
        }
    } else if (d->window && d->window->isVisible()) {
        d->window->hide();
        emit windowVisibleChanged();
    }
}

void USBModeAgent::showNotification(USBModeSelector::Notification type)
{
    QVariantHash hints;
    QString body;
    QString icon;
    int urgency = 2;

    if (type == USBModeSelector::Charging) {
        hints.insert(LipstickNotification::HINT_CATEGORY, "x-nemo.battery");
        body = qtTrId("qtn_usb_charging");
    } else if (type == USBModeSelector::Locked) {
        icon = QString::fromUtf8("icon-system-warning");
        body = qtTrId("qtn_usb_device_locked");
    } else if (type == USBModeSelector::Disconnected) {
        icon = QString::fromUtf8("icon-system-usb");
        body = qtTrId("qtn_usb_disconnected");
        urgency = 1;
    } else {
        icon = QString::fromUtf8("icon-system-usb");
        hints.insert(LipstickNotification::HINT_FEEDBACK, "accessory_connected");
        switch (type) {
        case USBModeSelector::ConnectionSharing:
            body = qtTrId("qtn_usb_connection_sharing_active");
            break;
        case USBModeSelector::MTP:
            body = qtTrId("qtn_usb_mtp_active");
            break;
        case USBModeSelector::MassStorage:
            body = qtTrId("qtn_usb_storage_active");
            break;
        case USBModeSelector::Developer:
            body = qtTrId("qtn_usb_developer_mode_active");
            break;
        case USBModeSelector::PCSuite:
            body = qtTrId("qtn_usb_sync_active");
            break;
        case USBModeSelector::Adb:
            body = qtTrId("qtn_usb_adb_active");
            break;
        case USBModeSelector::Diag:
            body = qtTrId("qtn_usb_diag_active");
            break;
        case USBModeSelector::Host:
            body = qtTrId("qtn_usb_host_mode_active");
            break;
        default:
            return;
        }
    }

    auto *manager = NotificationManager::instance(true);
    hints.insert(LipstickNotification::HINT_VISIBILITY, QLatin1String("public"));
    hints.insert(LipstickNotification::HINT_URGENCY, urgency);
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);

    if (d->notificationId)
        manager->CloseNotification(d->notificationId);
    d->notificationId = manager->Notify(manager->systemApplicationName(), 0, icon,
                                       QString(), body, QStringList(), hints, -1);
}

void USBModeAgent::notificationClosed(uint id)
{
    if (d->notificationId == id)
        d->notificationId = 0;
}

void USBModeAgent::preparingModeChanged(const QString &mode)
{
    Private *data = d;
    if (!mode.isEmpty()) {
        if (data->timerId)
            killTimer(data->timerId);
        data->interval = 5000;
        data->timerId = startTimer(data->interval, Qt::CoarseTimer);
    } else if (data->timerId) {
        killTimer(data->timerId);
        data->timerId = 0;
        data->interval = 0;
    }
}

void USBModeAgent::timerEvent(QTimerEvent *event)
{
    Private *data = d;
    const QString mode = data->selector->preparingMode();
    if (event->timerId() != data->timerId)
        return;

    if (mode.isEmpty()) {
        preparingModeChanged(QString());
        return;
    }
    if (data->interval != 15000) {
        killTimer(data->timerId);
        data->interval = 15000;
        data->timerId = startTimer(data->interval, Qt::CoarseTimer);
    }

    QString body;
    body = mode == "mtp" ? qtTrId("qtn_usb_preparing_mtp")
                         : qtTrId("qtn_usb_preparing_unknown");

    auto *manager = NotificationManager::instance(true);
    QVariantHash hints;
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);
    hints.insert(LipstickNotification::HINT_URGENCY, 2);
    hints.insert(LipstickNotification::HINT_VISIBILITY, QLatin1String("public"));
    manager->Notify(manager->systemApplicationName(), 0, "icon-system-usb",
                    QString(), body, QStringList(), hints, -1);
}

void USBModeAgent::showError(const QString &code)
{
    if (errorMessages.contains(code)) {
        auto *manager = NotificationManager::instance(true);
        QVariantHash hints;
        hints.insert(LipstickNotification::HINT_FEEDBACK, "general_warning");
        hints.insert(LipstickNotification::HINT_URGENCY, 2);
        hints.insert(LipstickNotification::HINT_TRANSIENT, true);
        manager->Notify(manager->systemApplicationName(), 0, "icon-system-usb",
                        QString(), qtTrId(errorMessages.value(code)), QStringList(), hints, -1);
    }
}
