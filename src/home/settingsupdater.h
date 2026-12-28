// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include "settingsblocker.h"

class SettingsUpdater : public QObject
{
    Q_OBJECT

public:
    explicit SettingsUpdater(QObject *parent = nullptr);
    ~SettingsUpdater() override = default;

private:
    void updateTopMenuShortcuts();

    // The ARM reference places the blocker four bytes past the QObject base.
    quint32 m_reserved;
    SettingsBlocker m_blocker;
};
