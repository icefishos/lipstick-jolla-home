// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QStringList>
#include <launcheritem.h>
#include <memory>

class Shortcuts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList lockscreenShortcuts READ lockscreenShortcuts NOTIFY lockscreenShortcutsChanged)

public:
    explicit Shortcuts(QObject *parent = nullptr);
    ~Shortcuts() override;

    QStringList lockscreenShortcuts() const;
    Q_INVOKABLE LauncherItem *itemForFilePath(const QString &desktopFile) const;
    Q_INVOKABLE bool isDesktopFile(const QString &file) const;

signals:
    void lockscreenShortcutsChanged();

private:
    struct Private;
    std::unique_ptr<Private> d;
};
