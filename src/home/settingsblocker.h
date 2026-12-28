// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QStringList>

class SettingsBlocker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList lockscreenShortcuts READ lockscreenShortcuts NOTIFY lockscreenShortcutsChanged)

public:
    explicit SettingsBlocker(QObject *parent = nullptr);
    ~SettingsBlocker() override;

    QStringList lockscreenShortcuts() const;

signals:
    void blockedShortcutsChanged();
    void lockscreenShortcutsChanged();

private:
    friend class SettingsUpdater;
    QStringList blockedShortcuts() const;
    void updateBlockedShortcuts();
    struct Private;
    Private *d;
};
