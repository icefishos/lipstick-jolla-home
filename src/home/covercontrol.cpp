// SPDX-License-Identifier: LGPL-2.1-only

#include "covercontrol.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QVariant>

CoverControl::CoverControl(QObject *parent)
    : QObject(parent)
{
}

int CoverControl::status() const
{
    return m_status;
}

void CoverControl::setStatus(int status)
{
    if (m_status != status) {
        m_status = status;
        QDBusMessage message = QDBusMessage::createSignal(
                "/com/jolla/lipstick", "com.jolla.lipstick", "coverstatus");
        message << QVariant(m_status);
        if (!QDBusConnection::sessionBus().send(message))
            qWarning() << Q_FUNC_INFO << "Unable to send signal com.jolla.lipstick.coverstatus: " << m_status;

        emit statusChanged();
    }
}
