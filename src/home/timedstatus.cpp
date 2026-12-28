// SPDX-License-Identifier: LGPL-2.1-only

#include "timedstatus.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDebug>
#include <timed-qt5/interface.h>

TimedStatus::TimedStatus(QObject *parent)
    : QObject(parent)
{
    Maemo::Timed::Interface timed;
    timed.alarm_present_changed_connect(this, SLOT(timedAlarmPresentChanged(bool)));

    const QDBusMessage message = QDBusMessage::createMethodCall(
            timed.service(), timed.path(), timed.interface(), "get_alarm_present");
    const QDBusPendingCall call = QDBusConnection::systemBus().asyncCall(message);
    auto *watcher = new QDBusPendingCallWatcher(call, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &TimedStatus::initialAlarmPresent);
}

TimedStatus::~TimedStatus()
{
    Maemo::Timed::Interface timed;
    timed.alarm_present_changed_disconnect(this, SLOT(timedAlarmPresentChanged(bool)));
}

bool TimedStatus::alarmPresent() const
{
    return m_alarmPresent;
}

void TimedStatus::timedAlarmPresentChanged(bool present)
{
    if (m_alarmPresent != present) {
        m_alarmPresent = present;
        emit alarmPresentChanged();
    }
}

void TimedStatus::initialAlarmPresent(QDBusPendingCallWatcher *watcher)
{
    QDBusPendingReply<bool> reply = *watcher;
    if (reply.isError())
        qWarning() << "get_alarm_present() failed:" << reply.error().message();
    else
        timedAlarmPresentChanged(reply.value());

    watcher->deleteLater();
}
