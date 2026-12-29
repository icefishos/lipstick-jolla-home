// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QStringList>
#include <memory>

class SettingsBlocker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList lockscreenShortcuts READ lockscreenShortcuts NOTIFY lockscreenShortcutsChanged)

public:
    explicit SettingsBlocker(QObject *parent = nullptr);
    ~SettingsBlocker() override;

    QStringList lockscreenShortcuts() const;
    void setLockscreenShortcuts(const QStringList &paths);

signals:
    void blockedShortcutsChanged();
    void lockscreenShortcutsChanged();

private:
    friend class SettingsUpdater;
    QStringList blockedShortcuts() const;
    struct Private;
    std::unique_ptr<Private> d;
};
