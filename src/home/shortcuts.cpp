// SPDX-License-Identifier: LGPL-2.1-only

#include "shortcuts.h"

#include "settingsblocker.h"

#include <launcherwatchermodel.h>

struct Shortcuts::Private
{
    std::unique_ptr<LauncherWatcherModel> model;
    std::unique_ptr<SettingsBlocker> blocker;
};

Shortcuts::Shortcuts(QObject *parent)
    : QObject(parent)
    , d(new Private{std::unique_ptr<LauncherWatcherModel>(new LauncherWatcherModel(this)),
                    std::unique_ptr<SettingsBlocker>(new SettingsBlocker(this))})
{
    d->model->setFilePaths(lockscreenShortcuts());
    connect(d->model.get(), &LauncherWatcherModel::filePathsChanged, this, [this] {
        d->blocker->setLockscreenShortcuts(d->model->filePaths());
    });
    connect(d->blocker.get(), &SettingsBlocker::lockscreenShortcutsChanged, this, [this] {
        d->model->setFilePaths(d->blocker->lockscreenShortcuts());
        emit lockscreenShortcutsChanged();
    });
}

Shortcuts::~Shortcuts() = default;

QStringList Shortcuts::lockscreenShortcuts() const
{
    return d->blocker->lockscreenShortcuts();
}

LauncherItem *Shortcuts::itemForFilePath(const QString &desktopFile) const
{
    const int count = d->model->itemCount();
    for (int index = 0; index < count; ++index) {
        auto *item = qobject_cast<LauncherItem *>(d->model->get(index));
        if (item && item->filePath() == desktopFile)
            return item;
    }
    return nullptr;
}

bool Shortcuts::isDesktopFile(const QString &file) const
{
    return file.endsWith(QStringLiteral(".desktop"));
}
