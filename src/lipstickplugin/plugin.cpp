// SPDX-License-Identifier: LGPL-2.1-only

#include <QCoreApplication>
#include <QLocale>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QTranslator>
#include <qqml.h>

#include "bluetoothobexsystemagent.h"
#include "bluetoothstatus.h"
#include "bluetoothsystemagent.h"
#include "launcherutil.h"
#include "launchmanager.h"
#include "mousetracker.h"
#include "peekfilter.h"
#include "shutdownmode.h"
#include "stackitem.h"
#include "systemdialogwindow.h"

class ItemStateUpdateBatcher : public QQuickItem
{
    Q_OBJECT
public:
    ItemStateUpdateBatcher(QQuickItem *parent = 0) : QQuickItem(parent) {}

    Q_INVOKABLE void requestStateUpdate() { polish(); }

signals:
    void stateUpdate();

protected:
    void updatePolish() override { emit stateUpdate(); }
};

class PixelAlignedItem : public QQuickItem
{
    Q_OBJECT
public:
    PixelAlignedItem(QQuickItem *parent = 0) : QQuickItem(parent), m_adjusting(false) {}

protected:
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override
    {
        if (m_adjusting) {
            QQuickItem::geometryChanged(newGeometry, oldGeometry);
            return;
        }
        const QPointF topLeft = newGeometry.topLeft();
        const QPointF position(qRound(topLeft.x()), qRound(topLeft.y()));
        if (topLeft == position) {
            QQuickItem::geometryChanged(newGeometry, oldGeometry);
        } else {
            m_adjusting = true;
            setPosition(position);
            m_adjusting = false;
        }
    }

private:
    bool m_adjusting;
};

class PixelAlignedFocusScope : public PixelAlignedItem
{
    Q_OBJECT
public:
    PixelAlignedFocusScope(QQuickItem *parent = 0)
        : PixelAlignedItem(parent)
    {
        setFlag(ItemIsFocusScope);
    }
};

static QObject *launcherUtilFactory(QQmlEngine *, QJSEngine *)
{
    return new LauncherUtil;
}

class SailfishLipstickPlugin : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.sailfish.components.lipstick")
public:
    class Translator : public QTranslator
    {
    public:
        Translator(QObject *parent)
            : QTranslator(parent)
        {
            qApp->installTranslator(this);
        }

        ~Translator()
        {
            qApp->removeTranslator(this);
        }
    };

    void initializeEngine(QQmlEngine *engine, const char *) override
    {
        Translator *engineeringEnglish = new Translator(engine);
        engineeringEnglish->load("sailfish-components-lipstick_eng_en", "/usr/share/translations");
        Translator *translator = new Translator(engine);
        translator->load(QLocale(), "sailfish-components-lipstick", "-", "/usr/share/translations");
    }

    void registerTypes(const char *) override
    {
        static const char *const uri = "Sailfish.Lipstick";
        qmlRegisterRevision<QWindow, 1>(uri, 1, 0);
        qmlRegisterRevision<QQuickWindow, 1>(uri, 1, 0);
        qmlRegisterType<SystemDialogWindow>(uri, 1, 0, "SystemDialogWindow");
        qmlRegisterType<PeekFilter>(uri, 1, 0, "PeekFilter");
        qmlRegisterType<StackItem>(uri, 1, 0, "StackItem");
        qmlRegisterType<ItemStateUpdateBatcher>(uri, 1, 0, "ItemStateUpdateBatcher");
        qmlRegisterType<PixelAlignedItem>(uri, 1, 0, "PixelAlignedItem");
        qmlRegisterType<PixelAlignedFocusScope>(uri, 1, 0, "PixelAlignedFocusScope");
        qmlRegisterType<BluetoothStatus>(uri, 1, 0, "BluetoothStatus");
        qmlRegisterType<BluetoothObexSystemAgent>(uri, 1, 0, "BluetoothObexSystemAgent");
        qmlRegisterType<BluetoothSystemAgent>(uri, 1, 0, "BluetoothSystemAgent");
        qmlRegisterUncreatableType<ShutdownMode>(uri, 1, 0, "ShutdownMode", "");
        qmlRegisterType<MouseTracker>(uri, 1, 0, "MouseTracker");
        qmlRegisterType<LaunchManager>(uri, 1, 0, "LaunchManager");
        qmlRegisterSingletonType<LauncherUtil>(uri, 1, 0, "LauncherUtil", launcherUtilFactory);
    }
};

#include "plugin.moc"
