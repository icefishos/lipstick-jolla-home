// SPDX-License-Identifier: LGPL-2.1-only

#include "pinqueryagent.h"
#include "pinqueryadaptor.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlError>
#include <QQmlInfo>
#include <QQuickItem>
#include <QScreen>
#include <homewindow.h>
#include <lipstickqmlpath.h>
#include <mdconfitem.h>
#include <qofonoextmodemmanager.h>
#include <qofonoextsiminfo.h>
#include <qofonomanager.h>
#include <qofonosimmanager.h>
#include <utility>

PinQueryAgent::PinQueryAgent(QObject *parent)
    : QObject(parent)
    , m_manager(QOfonoManager::instance())
    , m_extendedManager(QOfonoExtModemManager::instance())
{
    m_validityTimeout.setSingleShot(true);
    m_validityTimeout.setInterval(30000);
    connect(&m_validityTimeout, &QTimer::timeout, this, &PinQueryAgent::updateSimState);

    new PinQueryAdaptor(this);
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/com/jolla/PinQuery", this, QDBusConnection::ExportAdaptors))
        qFatal("Can't register /com/jolla/PinQuery object for the D-Bus service.");
    if (!bus.registerService("com.jolla.PinQuery"))
        qFatal("Can't register com.jolla.PinQuery service on the session bus");

    m_simStatus = SimUndefined;
    m_required = false;
    auto *manager = m_manager.data();
    connect(manager, &QOfonoManager::modemAdded, this, &PinQueryAgent::modemAdded);
    connect(manager, &QOfonoManager::modemRemoved, this, &PinQueryAgent::modemRemoved);
    connect(manager, &QOfonoManager::availableChanged, this, &PinQueryAgent::managerAvailable);
    auto *extendedManager = m_extendedManager.data();
    connect(extendedManager, &QOfonoExtModemManager::enabledModemsChanged,
            this, &PinQueryAgent::enabledModemsChanged);
    connect(extendedManager, &QOfonoExtModemManager::readyChanged, this, [manager, this] {
        managerAvailable(manager->available());
    });
    connect(extendedManager, &QOfonoExtModemManager::presentSimsChanged, this, [manager, this] {
        managerAvailable(manager->available());
    });
    connect(extendedManager, &QOfonoExtModemManager::presentSimChanged,
            this, [this](int, bool present) {
        if (m_extendedManager->valid()) {
            if (m_warnOnSimRemove && !present)
                showSimWarning(QStringLiteral("SimRemoved"), RemovalWarning);
            else if (m_rebootOnSimInsert && present)
                showSimWarning(QStringLiteral("SimReboot"), InsertionWarning);
        }
    });

    MDConfItem obsoleteIdentity(QStringLiteral("/apps/jolla-settings/cellular_subscriberidentity"));
    obsoleteIdentity.unset();
    const MDConfItem insertPolicy(QStringLiteral("/desktop/lipstick-jolla-home/reboot_on_sim_insert"));
    m_rebootOnSimInsert = insertPolicy.value(false).toBool();
    const MDConfItem removePolicy(QStringLiteral("/desktop/lipstick-jolla-home/reboot_warning_on_sim_remove"));
    m_warnOnSimRemove = removePolicy.value(false).toBool();
}

PinQueryAgent::~PinQueryAgent()
{
    delete m_window;
}

bool PinQueryAgent::enabled() const { return m_enabled; }
bool PinQueryAgent::simPinRequired() const { return m_required; }
bool PinQueryAgent::simPinCompleted() const { return m_completed; }
PinQueryAgent::SimStatus PinQueryAgent::simStatus() const { return m_simStatus; }
PinQueryAgent::ModemStatus PinQueryAgent::modemStatus() const { return m_modemStatus; }
QString PinQueryAgent::modemPath() const { return m_path; }
QString PinQueryAgent::simName() const { return m_simName; }
bool PinQueryAgent::isWindowVisible() const
{
    return m_window && m_window->isVisible();
}

void PinQueryAgent::setEnabled(bool enabled)
{
    if (m_enabled != enabled) {
        m_enabled = enabled;
        emit enabledChanged();
        showPinInput();
    }
}

void PinQueryAgent::setSimPinCompleted(bool completed)
{
    if (m_completed == completed)
        return;
    if (completed) {
        m_requestedPath.clear();
        m_skippedModems.clear();
    }
    m_completed = completed;
    emit simPinCompletedChanged();
}

bool PinQueryAgent::skipSimPin()
{
    emit requestCanceled(m_path);
    return !handleNextSimPin();
}

void PinQueryAgent::closeWindow()
{
    disconnect(m_window->rootObject(), SIGNAL(done()), this, SLOT(closeWindow()));
    m_window->hide();
    if (!m_window->rootObject()->property("restarting").toBool())
        showPinInput();
}

void PinQueryAgent::setupWarningWindow(QString title, const QUrl &source)
{
    if (!m_window) {
        m_window = new HomeWindow;
        m_window->setCategory(QString::fromLatin1("dialog"));
        m_window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
    }
    m_window->setWindowTitle(title);
    m_window->setSource(source);
}

void PinQueryAgent::showSimWarning(const QString &title, WarningType type)
{
    if (!m_enabled || !m_completed)
        return;

    setupWarningWindow(title, QmlPath::to("sim/SimReboot.qml"));
    if (m_window->hasErrors()) {
        qmlInfo(m_window) << "Errors while loading SimReboot.qml:" << m_window->errors();
        return;
    }
    m_window->setContextProperty("__system", this);
    m_window->rootObject()->setProperty("warningType", type);
    connect(m_window->rootObject(), SIGNAL(done()), this, SLOT(closeWindow()));
    m_window->showFullScreen();
    m_window->rootObject()->setProperty("shouldBeVisible", true);
}

void PinQueryAgent::showPinInput()
{
    if (m_enabled && m_simStatus == SimReady && m_required && !isWindowVisible()) {
        m_pinAdvanceRequested = false;
        setSimPinCompleted(false);
        emit showSimPinInput();
    }
}

bool PinQueryAgent::handleNextSimPin()
{
    if (!m_requestedPath.isEmpty())
        return false;

    m_skippedModems.append(m_path);
    simStateChanged();
    return m_required;
}

void PinQueryAgent::modemAdded(const QString &path)
{
    if (m_simManagers.contains(path) || !m_extendedManager->ready())
        return;

    auto *sim = new QOfonoSimManager(this);
    sim->setModemPath(path);
    connect(sim, SIGNAL(pinRequiredChanged(int)), this, SLOT(simStateChanged()));
    connect(sim, SIGNAL(presenceChanged(bool)), this, SLOT(simStateChanged()));
    connect(sim, SIGNAL(validChanged(bool)), this, SLOT(simStateChanged()));
    connect(sim, SIGNAL(subscriberIdentityChanged(QString)),
            this, SLOT(subscriberIdentityChanged(QString)));
    m_simManagers.insert(path, sim);
    m_validityTimeout.start();

    auto *info = new QOfonoExtSimInfo(this);
    info->setModemPath(path);
    m_simInfo.insert(path, info);
    if (m_simManagers.size() == 1) {
        m_modemStatus = ModemReady;
        emit modemStatusChanged();
    }
    if (m_lastInitialModem)
        selectSim();
}

void PinQueryAgent::modemRemoved(const QString &path)
{
    delete m_simManagers.take(path);
    delete m_simInfo.take(path);
    if (m_simManagers.isEmpty()) {
        m_modemStatus = NoModem;
        emit modemStatusChanged();
    }
    selectSim();
}

void PinQueryAgent::managerAvailable(bool available)
{
    if (!available)
        return;

    if (m_extendedManager->ready()) {
        const QStringList modems = m_manager->modems();
        if (modems.isEmpty()) {
            m_modemStatus = NoModem;
            m_simStatus = NoSim;
            emit modemStatusChanged();
            emit simStatusChanged();
        } else {
            for (int i = 0; i < modems.size(); ++i) {
                m_lastInitialModem = i == modems.size() - 1;
                modemAdded(modems.at(i));
            }
            simStateChanged();
        }
    }
}

void PinQueryAgent::enabledModemsChanged(QStringList modems)
{
    if (m_enabledModems.isEmpty()) {
        m_enabledModems = modems;
        return;
    }
    for (int i = 0; i < modems.size(); ++i) {
        if (!m_enabledModems.contains(modems.at(i))) {
            qDebug() << "Enabled modems added. Check SIM PIN";
            m_pinAdvanceRequested = true;
            m_requestedPath = modems.at(i);
            break;
        }
    }
    m_enabledModems = modems;
}

void PinQueryAgent::simStateChanged()
{
    if (auto *sim = qobject_cast<QOfonoSimManager *>(sender())) {
        if (!sim->isValid())
            return;
    }
    updateSimState();
}

bool PinQueryAgent::isSimExpected(const QString &modemPath) const
{
    if (m_extendedManager->enabledModems().contains(modemPath)) {
        const int index = m_extendedManager->availableModems().indexOf(modemPath);
        return m_extendedManager->simPresentAt(index);
    }
    return false;
}

bool PinQueryAgent::selectSim()
{
    m_required = false;
    bool present = false;
    for (auto it = m_simManagers.begin(); it != m_simManagers.end(); ++it) {
        auto *sim = it.value();
        if (!m_validityTimeout.isActive() && !sim->isValid()) {
            qWarning() << "PinQueryAgent: SimManager validity wait timed out. ignoring"
                       << sim->modemPath();
            continue;
        }
        if (!sim->isValid())
            return false;
        if (isSimExpected(it.key()) && !sim->present())
            return false;
        if (m_requestedPath.isEmpty() || it.key() == m_requestedPath)
            present = true;
    }

    if (!m_extendedManager->presentSimCount()) {
        m_simStatus = NoSim;
    } else if (!present) {
        m_simStatus = SimUndefined;
    } else {
        m_simStatus = SimReady;
        for (auto it = m_simManagers.begin(); it != m_simManagers.end(); ++it) {
            auto *sim = it.value();
            if ((!m_requestedPath.isEmpty() && it.key() != m_requestedPath)
                    || m_skippedModems.contains(it.key()) || !sim->present())
                continue;
            const auto pin = sim->pinRequired();
            if (pin == QOfonoSimManager::SimPin || pin == QOfonoSimManager::SimPuk) {
                m_path = it.key();
                m_simName = m_simInfo.value(it.key())->serviceProviderName();
                m_required = true;
                return true;
            }
        }
    }

    if (m_modemStatus == ModemUndefined || m_modemStatus == NoModem)
        setSimPinCompleted(true);
    return true;
}

void PinQueryAgent::updateSimState()
{
    const struct {
        QString path;
        QString name;
        SimStatus status;
        bool required;
    } previous{m_path, m_simName, m_simStatus, m_required};
    if (selectSim()) {
        if (m_path != previous.path)
            emit modemPathChanged();
        if (m_simStatus != previous.status)
            emit simStatusChanged();
        if (m_required != previous.required)
            emit simPinRequiredChanged();

        if (!m_required)
            setSimPinCompleted(true);
        if ((m_required && (!previous.required || previous.path != m_path)) || m_pinAdvanceRequested)
            showPinInput();
    }
}

void PinQueryAgent::subscriberIdentityChanged(const QString &imsi)
{
    if (!imsi.isEmpty()) {
        auto *sim = qobject_cast<QOfonoSimManager *>(sender());
        if (sim) {
            const QString prefix = QStringLiteral("/apps/jolla-settings/last_cellular_subscriberidentities");
            MDConfItem item(prefix + sim->modemPath());
            item.set(imsi);
        }
    }
}

bool PinQueryAgent::authorizeRequest() const
{
    if (!calledFromDBus())
        return true;
    const auto bus = connection();
    if (!bus.interface())
        return false;
    const QDBusReply<uint> sender = bus.interface()->servicePid(message().service());
    if (!sender.isValid() || !sender.value())
        return false;

    const QFileInfo process(QStringLiteral("/proc/%1").arg(sender.value()));
    if (process.group() == QLatin1String("privileged") || process.owner() == QLatin1String("root"))
        return true;

    sendErrorReply(QDBusError::AccessDenied,
                   QStringLiteral("PID %1 is not in privileged group").arg(sender.value()));
    return false;
}

void PinQueryAgent::requestSimPin(const QString &path)
{
    if (!authorizeRequest() || !m_extendedManager->ready() || !m_manager->available()
            || isWindowVisible() || !simPinCompleted())
        return;
    m_requestedPath = path;
    simStateChanged();
    showPinInput();
}

PinQueryAdaptor::PinQueryAdaptor(PinQueryAgent *agent)
    : QDBusAbstractAdaptor(agent)
{
    setAutoRelaySignals(true);
}

void PinQueryAdaptor::requestSimPin()
{
    static_cast<PinQueryAgent *>(parent())->requestSimPin(QString());
}

void PinQueryAdaptor::requestSimPin(const QString &modemPath)
{
    static_cast<PinQueryAgent *>(parent())->requestSimPin(modemPath);
}
