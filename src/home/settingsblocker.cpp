// SPDX-License-Identifier: LGPL-2.1-only

#include "settingsblocker.h"

#include "appblacklist.h"

#include <QFileInfo>
#include <QSharedPointer>
#include <accesspolicy.h>
#include <deviceinfo.h>
#include <mdconfitem.h>
#include <qofonoextmodemmanager.h>
#include <sailfishaccesscontrol.h>
#include <unistd.h>

struct SettingsBlocker::Private
{
    explicit Private(SettingsBlocker *owner);

    QStringList blockedShortcuts() const;
    QStringList lockscreenShortcuts() const;
    void setLockscreenShortcuts(const QStringList &paths);
    void writeMaskedSettings() const;
    void setHasModems(bool available);

    SettingsBlocker *owner;
    Sailfish::AccessPolicy *policy;
    QSharedPointer<QOfonoExtModemManager> modems;
    MDConfItem shortcuts;
    bool hasModems;
};

__attribute__((always_inline)) inline void SettingsBlocker::Private::writeMaskedSettings() const
{
    const QStringList blocked = blockedShortcuts();
    MDConfItem masked("/apps/jolla-settings/maskedSettings");
    masked.set(blocked);
    masked.sync();
}

__attribute__((always_inline)) inline void SettingsBlocker::Private::setHasModems(bool available)
{
    if (hasModems != available) {
        hasModems = available;
        writeMaskedSettings();
        emit owner->blockedShortcutsChanged();
    }
}

SettingsBlocker::Private::Private(SettingsBlocker *owner)
    : owner(owner)
    , policy(new Sailfish::AccessPolicy)
    , modems(QOfonoExtModemManager::instance())
    , shortcuts("/desktop/lipstick-jolla-home/lock_screen_shortcuts")
    , hasModems(modems->valid() && !modems->availableModems().isEmpty())
{
    writeMaskedSettings();
}

QStringList SettingsBlocker::Private::blockedShortcuts() const
{
    QStringList blocked;
    const QVariantList appBlacklist = AppBlacklist().list();
    for (const QVariant &entry : appBlacklist)
        blocked.append(entry.toString());

    if (!hasModems) {
        blocked.append({
            "system_settings/connectivity/mobile",
            "system_settings/security/pin_code",
            "system_settings/connectivity/tethering",
            "system_settings/connectivity/mobile/context0",
            "system_settings/connectivity/tethering/wlan_hotspot_switch",
            "applications/jolla-messages.desktop"
        });
    }

    if (!policy->cameraAppEnabled()) {
        blocked.append({
            "system_settings/look_and_feel/topmenu/flashlight/enable_switch",
            "system_settings/look_and_feel/topmenu/actions/take_a_selfie",
            "/usr/share/applications/jolla-camera.desktop",
            "/usr/share/applications/jolla-camera-viewfinder.desktop"
        });
    }

    const DeviceInfo device;
    if (!device.hasFeature(DeviceInfo::FeatureBattery)) {
        blocked.append({
            "system_settings/system/battery",
            "system_settings/system/battery/battery_saving_switch"
        });
    }

    if (!policy->browserEnabled()) {
        blocked.append({
            "/usr/share/applications/sailfish-browser.desktop",
            "system_settings/look_and_feel/topmenu/actions/search_the_web"
        });
    }

    if (!sailfish_access_control_hasgroup(geteuid(), "sailfish-system")) {
        blocked.append({
            "/usr/share/applications/fingerterm.desktop",
            "/usr/share/applications/store-client.desktop"
        });
    }

    return blocked;
}

SettingsBlocker::SettingsBlocker(QObject *parent)
    : QObject(parent)
    , d(new Private(this))
{
    connect(d->modems.data(), &QOfonoExtModemManager::availableModemsChanged, this,
            [this](const QStringList &modems) {
        d->setHasModems(!modems.isEmpty());
    });
    connect(d->modems.data(), &QOfonoExtModemManager::validChanged, this, [this](bool valid) {
        d->setHasModems(valid && !d->modems->availableModems().isEmpty());
    });
    connect(d->policy, &Sailfish::AccessPolicy::cameraAppEnabledChanged, this, [this] {
        d->writeMaskedSettings();
        emit blockedShortcutsChanged();
        emit lockscreenShortcutsChanged();
    });
    connect(d->policy, &Sailfish::AccessPolicy::browserEnabledChanged, this, [this] {
        d->writeMaskedSettings();
        emit blockedShortcutsChanged();
    });
    connect(&d->shortcuts, &MDConfItem::valueChanged, this, &SettingsBlocker::lockscreenShortcutsChanged);
}

SettingsBlocker::~SettingsBlocker()
{
    delete d->policy;
    delete d;
}

QStringList SettingsBlocker::blockedShortcuts() const
{
    return d->blockedShortcuts();
}

QStringList SettingsBlocker::lockscreenShortcuts() const
{
    return d->lockscreenShortcuts();
}

QStringList SettingsBlocker::Private::lockscreenShortcuts() const
{
    const QVariant configured = shortcuts.value();
    if (!configured.isValid())
        return QStringList();

    QStringList shortcuts = configured.toStringList();
    const QStringList blocked = blockedShortcuts();
    for (const QString &entry : blocked)
        shortcuts.removeAll(entry);
    return shortcuts;
}

void SettingsBlocker::setLockscreenShortcuts(const QStringList &paths)
{
    d->setLockscreenShortcuts(paths);
}

void SettingsBlocker::Private::setLockscreenShortcuts(const QStringList &paths)
{
    QStringList current = lockscreenShortcuts();
    QStringList updated;
    for (const QString &entry : current) {
        if (QFileInfo(entry).completeSuffix() != QStringLiteral("desktop")
                || paths.contains(entry, Qt::CaseInsensitive))
            updated.append(entry);
    }
    for (const QString &path : paths) {
        if (!updated.contains(path, Qt::CaseInsensitive))
            updated.append(path);
    }
    if (updated != current)
        shortcuts.set(updated);
}
