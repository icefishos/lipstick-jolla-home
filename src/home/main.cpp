// SPDX-License-Identifier: LGPL-2.1-only

#include "appblacklist.h"
#include "appcontrol.h"
#include "coveractionmodel.h"
#include "covercontrol.h"
#include "diskspacewatcher.h"
#include "eventswindow.h"
#include "fileutils.h"
#include "hwkbdlayoutswitcher.h"
#include "jollanotificationgroupmodel.h"
#include "jollanotificationlistmodel.h"
#include "jollasysteminfo.h"
#include "latch.h"
#include "launcherview.h"
#include "locationstatus.h"
#include "lockscreen.h"
#include "mrusortedmodel.h"
#include "multipointtouchdrag.h"
#include "networktrafficmonitor.h"
#include "notificationgroup.h"
#include "nfcagent.h"
#include "ofonoerrornotification.h"
#include "openfileagent.h"
#include "persistentswitchermodel.h"
#include "pinqueryagent.h"
#include "screenshotdbusservice.h"
#include "settingsupdater.h"
#include "shortcuts.h"
#include "shutterkeyhandler.h"
#include "storagedevicelistener.h"
#include "switchermodel.h"
#include "timedstatus.h"
#include "topmenuwindow.h"
#include "usbmodeagent.h"
#include "voicecallagent.h"
#include "windowcache.h"
#include "windowtype.h"

#include <QAbstractListModel>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QTimer>
#include <QTranslator>
#include <cstdio>
#include <cstdlib>
#include <homeapplication.h>
#include <homewindow.h>
#include <lipstickcompositor.h>
#include <lipstickqmlpath.h>
#include <mdconfitem.h>
#include <notificationmanager.h>
#include <qqml.h>
#include <sys/stat.h>

QML_DECLARE_TYPE(MruSortedModel)

namespace {

constexpr char lipstickModule[] = "com.jolla.lipstick";
// The main translation unit initializes its own UDisks signal constants.
[[maybe_unused]] const QString propertiesChangedSignal = QStringLiteral("PropertiesChanged");
[[maybe_unused]] const QString interfacesAddedSignal = QStringLiteral("InterfacesAdded");
[[maybe_unused]] const QString interfacesRemovedSignal = QStringLiteral("InterfacesRemoved");
[[maybe_unused]] const QString cryptoBackingDevice = QStringLiteral("CryptoBackingDevice");
const QString homePath = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);

template<class T>
QObject *createSingleton(QQmlEngine *engine, QJSEngine *)
{
    return new T(engine);
}

// Preserve the out-of-line registrations used by the shipped executable.
template<class T>
[[gnu::noinline, gnu::optimize("no-ipa-cp")]]
int registerHomeType(const char *uri, int major, int minor, const char *name)
{
    return qmlRegisterType<T>(uri, major, minor, name);
}

[[gnu::noinline, gnu::optimize("no-ipa-cp")]]
int registerWindowType(const char *uri, int major, int minor, const char *name, const QString &reason)
{
    return qmlRegisterUncreatableType<WindowType>(uri, major, minor, name, reason);
}

template<class T>
[[gnu::noinline, gnu::optimize("no-ipa-cp")]]
int registerHomeSingleton(const char *uri, int major, int minor, const char *name,
                          QObject *(*factory)(QQmlEngine *, QJSEngine *))
{
    return qmlRegisterSingletonType<T>(uri, major, minor, name, factory);
}

}

int main(int argc, char **argv)
{
    QFile memoryTasks("/sys/fs/cgroup/memory/noswapping/tasks");
    if (memoryTasks.open(QIODevice::WriteOnly)) {
        memoryTasks.write("0");
        memoryTasks.close();
    } else {
        qWarning() << "Could not open /sys/fs/cgroup/memory/noswapping/tasks for disabling caching";
    }

    QFile cpuTasks("/sys/fs/cgroup/cpu,cpuacct/interactive/tasks");
    if (cpuTasks.open(QIODevice::WriteOnly)) {
        cpuTasks.write("0");
        cpuTasks.close();
    } else {
        qWarning() << "Could not open /sys/fs/cgroup/cpu,cpuacct/interactive/tasks for disabling caching";
    }

    const QDir homeQml("/usr/share/lipstick-jolla-home-qt5/");
    QmlPath::append(homeQml.canonicalPath());
    HomeApplication application(argc, argv, QString());

    setenv("EGL_PLATFORM", "wayland", 1);
    setenv("QT_QPA_PLATFORM", "wayland", 1);
    setenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1", 1);
    new ScreenshotDBusService(&application);
    new StorageDeviceListener(&application);

    QTranslator english;
    english.load("lipstick-jolla-home_eng_en", "/usr/share/translations");
    QCoreApplication::installTranslator(&english);
    QTranslator localized;
    localized.load(QLocale(), "lipstick-jolla-home", "-", "/usr/share/translations");
    QCoreApplication::installTranslator(&localized);

    qmlRegisterType<QAbstractListModel>();
    qmlRegisterType<NotificationGroup>();
    qmlRegisterType<CoverActionModel>("com.jolla.coveractions", 0, 1, "CoverActionModel");
    qmlRegisterType<SwitcherModel>(lipstickModule, 0, 1, "SwitcherModel");
    qmlRegisterType<JollaNotificationGroupModel>(lipstickModule, 0, 1, "JollaNotificationGroupModel");
    qmlRegisterType<JollaNotificationListModel>(lipstickModule, 0, 1, "JollaNotificationListModel");
    qmlRegisterType<MruSortedModel>(lipstickModule, 0, 1, "MruSortedModel");
    registerHomeType<MultiPointTouchDrag>(lipstickModule, 0, 0, "MultiPointTouchDrag");
    registerHomeType<LocationStatus>(lipstickModule, 0, 1, "LocationStatus");
    registerHomeType<PersistentSwitcherModel>(lipstickModule, 0, 1, "PersistentSwitcherModel");
    registerHomeType<WindowCache>(lipstickModule, 0, 1, "WindowCache");
    registerHomeType<Latch>(lipstickModule, 0, 1, "Latch");
    registerHomeType<NetworkTrafficMonitor>(lipstickModule, 0, 1, "NetworkTrafficMonitor");
    registerHomeType<VoicecallAgent>(lipstickModule, 0, 1, "VoicecallAgent");
    registerHomeType<Shortcuts>(lipstickModule, 0, 1, "Shortcuts");
    registerHomeType<ShutterKeyHandler>(lipstickModule, 0, 1, "ShutterKeyHandler");
    registerWindowType(lipstickModule, 0, 1, "WindowType", "Namespace");
    registerHomeSingleton<JollaSystemInfo>(lipstickModule, 0, 1, "JollaSystemInfo", createSingleton<JollaSystemInfo>);
    registerHomeSingleton<AppControl>(lipstickModule, 0, 1, "AppControl", createSingleton<AppControl>);
    registerHomeSingleton<AppBlacklist>(lipstickModule, 0, 1, "AppBlacklist", createSingleton<AppBlacklist>);
    registerHomeSingleton<CoverControl>(lipstickModule, 0, 1, "CoverControl", createSingleton<CoverControl>);
    MDConfItem fakeOperator("/desktop/lipstick-jolla-home/fake_operator");
    const QVariant fakeOperatorValue = fakeOperator.value();
    if (fakeOperatorValue.isValid()) {
        application.engine()->rootContext()->setContextProperty(
                "fakeOperator", QVariant(fakeOperatorValue.toString()));
    } else {
        application.engine()->rootContext()->setContextProperty("fakeOperator", QVariant(""));
    }
    registerHomeSingleton<PinQueryAgent>(lipstickModule, 0, 1, "PinQueryAgent", createSingleton<PinQueryAgent>);
    qmlRegisterSingletonType(QUrl(QmlPath::to("main/Desktop.qml").url()), lipstickModule, 0, 1, "Desktop");
    registerHomeType<FileUtils>(lipstickModule, 0, 1, "FileUtils");
    registerHomeType<TimedStatus>(lipstickModule, 0, 1, "TimedStatus");
    application.setCompositorPath(QmlPath::to("compositor.qml").url());
    const QFileInfo setupMarker(homePath + "/.config/jolla-startupwizard-usersession-done");
    const bool setupDone = setupMarker.exists();
    const bool recentInstall = !setupDone
            || setupMarker.created().daysTo(QDateTime::currentDateTime()) < 3;
    auto *engine = application.engine();
    engine->rootContext()->setContextProperty("isRecentInstall", QVariant(recentInstall));

    MDConfItem shortcuts("/desktop/lipstick-jolla-home/lock_screen_shortcuts");
    if (shortcuts.value().isValid()) {
        QStringList entries = shortcuts.value().toStringList();
        QStringList desktopEntries;
        for (const QString &entry : entries) {
            if (entry.endsWith(QLatin1String(".desktop"), Qt::CaseSensitive))
                desktopEntries.append(entry);
        }
        if (entries != desktopEntries)
            shortcuts.set(desktopEntries);
    }

    if (!setupDone) {
        QQmlComponent blanker(application.engine(), QmlPath::to("system/StartupScreenBlanker.qml"));
        if (blanker.status() == QQmlComponent::Ready) {
            if (QObject *window = blanker.create(application.engine()->rootContext()))
                QTimer::singleShot(30000, window, SLOT(hide()));
        } else {
            qWarning() << "Lipstick: unable to load StartupScreenBlanker:" << blanker.errorString();
        }
    }

    MDConfItem autoPinRequest("/desktop/lipstick-jolla-home/auto_pin_request");
    autoPinRequest.set(setupDone);
    autoPinRequest.sync();
    application.setQmlPath(QmlPath::to("main.qml").url());
    application.mainWindowInstance()->showFullScreen();
    new LauncherView(&application);
    new TopMenuWindow(&application);
    new EventsWindow(&application);
    new LockScreen(&application);
    new SettingsUpdater(&application);
    new DiskSpaceWatcher(&application);
    new OfonoErrorNotification(&application);
    new NfcAgent(&application);
    new USBModeAgent(&application);
    new OpenFileAgent(&application);
    new HWKbdLayoutSwitcher(&application);
    auto *manager = NotificationManager::instance(true);
    QObject::connect(manager, &NotificationManager::remoteActionActivated, &application,
                     [](const QString &action, bool trusted) {
        QMetaObject::invokeMethod(LipstickCompositor::instance(), "invokeRemoteAction",
                                  Q_ARG(QVariant, QVariant(action)),
                                  Q_ARG(QVariant, QVariant(trusted)));
    }, Qt::DirectConnection);

    manager = NotificationManager::instance(true);
    QObject::connect(manager, &NotificationManager::remoteTextActionActivated, &application,
                     [](const QString &action, const QString &text, bool trusted) {
        QMetaObject::invokeMethod(LipstickCompositor::instance(), "invokeRemoteTextAction",
                                  Q_ARG(QVariant, QVariant(action)),
                                  Q_ARG(QVariant, QVariant(text)),
                                  Q_ARG(QVariant, QVariant(trusted)));
    }, Qt::DirectConnection);
    if (std::getenv("XDG_RUNTIME_DIR") && std::getenv("WAYLAND_DISPLAY")) {
        char socketPath[4096];
        const char *runtimeDirectory = std::getenv("XDG_RUNTIME_DIR");
        const char *display = std::getenv("WAYLAND_DISPLAY");
        std::snprintf(socketPath, sizeof(socketPath), "%s/%s", runtimeDirectory, display);
        chmod(socketPath, 0766);
    }
    return application.exec();
}
