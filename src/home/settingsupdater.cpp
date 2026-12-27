#include "settingsupdater.h"

#include <mdconfgroup.h>

namespace {

const QString userShortcuts = QStringLiteral("topmenu_shortcuts_user");
const QString shortcuts = QStringLiteral("topmenu_shortcuts");
const QString shortcutsEnabled = QStringLiteral("topmenu_shortcuts_enabled");

}

SettingsUpdater::SettingsUpdater(QObject *parent)
    : QObject(parent)
    , m_blocker(this)
{
    connect(&m_blocker, &SettingsBlocker::blockedShortcutsChanged, this,
            [this] { updateTopMenuShortcuts(); });
    updateTopMenuShortcuts();
}

SettingsUpdater::~SettingsUpdater() = default;

void SettingsUpdater::updateTopMenuShortcuts()
{
    MDConfGroup settings;
    settings.setPath(QStringLiteral("/desktop/lipstick-jolla-home"));
    if (!settings.value(userShortcuts).isValid())
        settings.setValue(userShortcuts, settings.value(shortcuts).isValid());

    if (!settings.value(userShortcuts, false).toBool()) {
        const QStringList blocked = m_blocker.blockedShortcuts();
        QStringList defaults;
        defaults << "system_settings/connectivity/mobile/context0"
                 << "system_settings/connectivity/wlan/enable_switch"
                 << "system_settings/connectivity/bluetooth/enable_switch"
                 << "system_settings/connectivity/flight/enable_switch"
                 << "system_settings/look_and_feel/events/flashlight/enable_switch"
                 << "system_settings/look_and_feel/display/orientation_lock"
                 << "system_settings/connectivity/gps_and_location/enable_location"
                 << "system_settings/connectivity/tethering/wlan_hotspot_switch"
                 << "system_settings/look_and_feel/display/brightness_slider"
                 << "system_settings/look_and_feel/topmenu/actions/connect_to_internet"
                 << "system_settings/look_and_feel/topmenu/actions/set_an_alarm"
                 << "system_settings/look_and_feel/topmenu/actions/take_a_selfie";
        for (const QString &entry : blocked)
            defaults.removeAll(entry);
        settings.setValue(shortcuts, defaults);
    }

    if (!settings.value(shortcutsEnabled).isValid())
        settings.setValue(shortcutsEnabled, true);
    settings.sync();
}
