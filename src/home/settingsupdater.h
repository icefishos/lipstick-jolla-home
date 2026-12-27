#pragma once

#include "settingsblocker.h"

class SettingsUpdater : public QObject
{
    Q_OBJECT

public:
    explicit SettingsUpdater(QObject *parent = nullptr);
    ~SettingsUpdater() override;

private:
    void updateTopMenuShortcuts();

    SettingsBlocker m_blocker;
};
