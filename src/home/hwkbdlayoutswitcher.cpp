// SPDX-License-Identifier: LGPL-2.1-only

#include "hwkbdlayoutswitcher.h"

#include <QCoreApplication>
#include <QDir>
#include <QKeyEvent>
#include <QSettings>
#include <lipstickcompositor.h>
#include <lipstickkeymap.h>
#include <lipsticknotification.h>
#include <mdconfitem.h>
#include <notificationmanager.h>

template __attribute__((noinline)) QList<QFileInfo>::QList(const QList<QFileInfo> &);

HWKbdLayoutSwitcher::HWKbdLayoutSwitcher(QObject *parent)
    : QObject(parent)
    , m_enabledLayouts(new MDConfItem("/sailfish/text_input/enabled_hw_layouts", this))
    , m_layout(new MDConfItem("/desktop/lipstick-jolla-home/layout", this))
{
    QCoreApplication::instance()->installEventFilter(this);

    const QDir directory("/usr/share/maliit/plugins/com/jolla/hwkbdlayouts/",
                         "*.conf", QDir::Name, QDir::AllEntries);
    Q_FOREACH (const QFileInfo &file, directory.entryInfoList()) {
        QSettings layout(file.absoluteFilePath(), QSettings::IniFormat);
        layout.setIniCodec("UTF-8");
        Q_FOREACH (const QString &group, layout.childGroups())
            m_layoutNames.insert(group, layout.value(group + QStringLiteral("/name")).toString());
    }
}

HWKbdLayoutSwitcher::~HWKbdLayoutSwitcher() = default;

bool HWKbdLayoutSwitcher::eventFilter(QObject *, QEvent *event)
{
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return false;

    const QSet<int> shortcut{Qt::Key_Control, Qt::Key_Space};
    const int key = static_cast<QKeyEvent *>(event)->key();
    if (!shortcut.contains(key))
        return false;

    const bool wasPressed = m_pressedKeys.contains(shortcut);
    if (event->type() == QEvent::KeyPress)
        m_pressedKeys.insert(key);
    else
        m_pressedKeys.remove(key);

    if (wasPressed || !m_pressedKeys.contains(shortcut))
        return false;

    switchLayout();
    return true;
}

void HWKbdLayoutSwitcher::switchLayout()
{
    const QStringList layouts = m_enabledLayouts->value().toStringList();
    auto *compositor = LipstickCompositor::instance();
    if (layouts.isEmpty() || !compositor->keymap())
        return;

    const int current = layouts.indexOf(compositor->keymap()->layout());
    const QString next = layouts.at((current + 1) % layouts.size());
    m_layout->set(next);
    showLayout(m_layoutNames[next]);
}

void HWKbdLayoutSwitcher::showLayout(const QString &name)
{
    auto *manager = NotificationManager::instance(true);
    QVariantHash hints;
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);
    m_notificationId = manager->Notify(manager->systemApplicationName(), m_notificationId,
                                       QString(), QString(), name, QStringList(), hints, -1);
}
