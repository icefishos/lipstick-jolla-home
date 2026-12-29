// SPDX-License-Identifier: LGPL-2.1-only

#include "nfcagent.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlError>
#include <QQmlInfo>
#include <QQuickItem>
#include <QScreen>
#include <homewindow.h>
#include <lipstickcompositor.h>
#include <lipsticknotification.h>
#include <lipstickqmlpath.h>
#include <lipsticksettings.h>
#include <ngfclient.h>
#include <notificationmanager.h>
Q_DECLARE_METATYPE(NfcAgent::Icon)

struct NfcAgent::Private
{
    explicit Private(NfcAgent *agent);
    ~Private();

    int showContent(const QString &title, const QString &content, bool isUri);
    int deferContent(const QString &title, const QString &content, bool isUri);
    void showLockedNotification(const QString &body);
    bool createWindow();

    NfcAgent *agent;
    HomeWindow *window;
    Ngf::Client *feedback;
    bool pending;
    QString pendingTitle;
    QString pendingContent;
    bool pendingUri;
};

NfcAgent::Private::Private(NfcAgent *agent)
    : agent(agent)
    , window(nullptr)
    , feedback(new Ngf::Client(agent))
    , pending(false)
    , pendingUri(false)
{
}

NfcAgent::Private::~Private()
{
    delete window;
    window = nullptr;
}

QDBusArgument &operator<<(QDBusArgument &argument, const NfcAgent::Icon &icon)
{
    argument.beginStructure();
    argument << icon.type << icon.data;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, NfcAgent::Icon &icon)
{
    argument.beginStructure();
    argument >> icon.type >> icon.data;
    argument.endStructure();
    return argument;
}

NfcAgent::NfcAgent(QObject *parent)
    : QDBusAbstractAdaptor(parent)
    , d(new Private(this))
{
    qDBusRegisterMetaType<Icon>();
    if (!QDBusConnection::systemBus().registerObject(QStringLiteral("/org/sailfishos/system_nfc"),
            QStringLiteral("org.sailfishos.system_nfc"), this, QDBusConnection::ExportAllSlots)) {
        qWarning() << "Failed to register NFC handler D-Bus object";
    }
    if (!QDBusConnection::systemBus().registerService(QStringLiteral("org.sailfishos.system_nfc"))) {
        qWarning() << "Failed to register NFC handler service";
    }
    if (!QDBusConnection::systemBus().connect("org.sailfishos.nfc.daemon", QString(),
            "org.sailfishos.nfc.Adapter", "TargetPresentChanged", this,
            SLOT(handleTargetPresentChanged(bool)))) {
        qWarning() << "Failed to register touch listener";
    }

    auto *settings = LipstickSettings::instance();
    connect(settings, &LipstickSettings::lockscreenVisibleChanged, this, &NfcAgent::screenUnlocked);
    if (auto *compositor = LipstickCompositor::instance())
        connect(compositor, &LipstickCompositor::displayOff, this, &NfcAgent::screenTurnedOff);
}

NfcAgent::~NfcAgent()
{
    delete d;
}

void NfcAgent::handleTargetPresentChanged(bool present)
{
    if (present) {
        d->feedback->connect();
        d->feedback->play("nfc_touch");
    }
}

void NfcAgent::closeWindow()
{
    Private *data = d;
    data->pendingContent.clear();
    data->window->hide();
    delete data->window;
    data->window = nullptr;
}

bool NfcAgent::Private::createWindow()
{
    if (window)
        return true;

    window = new HomeWindow;
    window->setCategory(QLatin1String("dialog"));
    window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
    window->setWindowTitle("NFC dialog");
    window->setSource(QmlPath::to("nfc/NfcDialog.qml"));
    if (window->hasErrors()) {
        qmlInfo(agent) << "Errors while loading NfcDialog.qml:" << window->errors();
        delete window;
        window = nullptr;
        return false;
    }

    QObject::connect(window->rootObject(), SIGNAL(hidden()), agent, SLOT(closeWindow()), Qt::QueuedConnection);
    return true;
}

[[gnu::noinline]]
int NfcAgent::Private::deferContent(const QString &title, const QString &content, bool isUri)
{
    pendingTitle = title;
    pendingContent = content;
    pendingUri = isUri;
    pending = true;
    return 1;
}

[[gnu::noinline, gnu::optimize("no-ipa-sra")]]
void NfcAgent::Private::showLockedNotification(const QString &body)
{
    auto *manager = NotificationManager::instance(true);
    QVariantHash hints;
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);
    hints.insert(LipstickNotification::HINT_URGENCY, 2);
    manager->Notify(manager->systemApplicationName(), 0, "icon-system-warning",
                    QString(), body, QStringList(), hints, -1);
}

int NfcAgent::Private::showContent(const QString &title, const QString &content, bool isUri)
{
    if (LipstickSettings::instance()->lockscreenVisible()) {
        showLockedNotification(qtTrId("lipstick-jolla-home-nfc_device_locked"));
        LipstickCompositor::instance()->showUnlockScreen();
        return deferContent(title, content, isUri);
    }

    if (!createWindow())
        return 0;
    window->rootObject()->setProperty("title", title);
    window->rootObject()->setProperty("content", content);
    window->rootObject()->setProperty("isUri", isUri);
    window->showFullScreen();
    window->rootObject()->setProperty("shouldBeVisible", true);
    return 1;
}

int NfcAgent::handleNfcTagUri(const QString &content)
{
    return d->showContent(QString(), content, true);
}

int NfcAgent::handleNfcTagText(const QString &content)
{
    return d->showContent(QString(), content, false);
}

int NfcAgent::handleNfcTagSmartPoster(const QString &uri, const QString &title, const QString &,
                                    uint, int, const NfcAgent::Icon &)
{
    return d->showContent(title, uri, true);
}

void NfcAgent::screenUnlocked()
{
    Private *data = d;
    if (!LipstickSettings::instance()->lockscreenVisible() && data->pending) {
        data->showContent(data->pendingTitle, data->pendingContent, data->pendingUri);
        data->pending = false;
        data->pendingTitle.clear();
        data->pendingContent.clear();
    }
}

void NfcAgent::screenTurnedOff()
{
    d->pending = false;
    d->pendingContent.clear();
}
