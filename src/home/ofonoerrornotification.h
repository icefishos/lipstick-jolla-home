// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QSharedPointer>

class QOfonoExtModemManager;

class OfonoErrorNotification : public QObject
{
    Q_OBJECT

public:
    explicit OfonoErrorNotification(QObject *parent = nullptr);
    ~OfonoErrorNotification() override = default;

private:
    QSharedPointer<QOfonoExtModemManager> m_manager;
};
