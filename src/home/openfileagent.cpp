// SPDX-License-Identifier: LGPL-2.1-only

#include "openfileagent.h"
#include <utility>

#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMap>
#include <QQmlError>
#include <QScreen>
#include <homewindow.h>
#include <launcheritem.h>
#include <launchermodel.h>
#include <lipstickcompositor.h>
#include <lipsticknotification.h>
#include <lipstickqmlpath.h>
#include <notificationmanager.h>
#include <mremoteaction.h>

namespace {

[[gnu::noinline]]
void showOpenError(const QString &message)
{
    auto *manager = NotificationManager::instance(false);
    if (!manager)
        return;
    QVariantHash hints;
    hints.insert(LipstickNotification::HINT_TRANSIENT, true);
    manager->Notify(manager->systemApplicationName(), 0, QString(), QString(),
                    message, QStringList(), hints, 0);
}

}

OpenFileAgent::OpenFileAgent(QObject *parent)
    : QAbstractItemModel(parent)
{
    auto *compositor = LipstickCompositor::instance();
    connect(compositor, &LipstickCompositor::openUrlRequested, this, &OpenFileAgent::openUrl);
    connect(compositor, &LipstickCompositor::checkMimeSupportedRequested,
            this, &OpenFileAgent::checkMimeSupported);
    connect(compositor, &LipstickCompositor::checkUrlSupportedRequested,
            this, &OpenFileAgent::checkUrlSupported);
    connect(&m_appSupport, &AppSupportDBusClient::launchersResolved,
            this, &OpenFileAgent::launchersResolved);
    connect(&m_appSupport, &AppSupportDBusClient::hasLaunchersResolved,
            this, &OpenFileAgent::hasLaunchersResolved);
}

OpenFileAgent::~OpenFileAgent()
{
    delete m_window;
    qDeleteAll(m_items);
}

QModelIndex OpenFileAgent::index(int row, int column, const QModelIndex &parent) const
{
    if (!parent.isValid() && row >= 0 && row < m_items.size() && column == 0)
        return createIndex(row, column);
    return {};
}

QModelIndex OpenFileAgent::parent(const QModelIndex &) const
{
    return {};
}

int OpenFileAgent::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_items.size();
}

QVariant OpenFileAgent::data(const QModelIndex &index, int role) const
{
    const Item *item = m_items.value(index.row());
    if (!item)
        return {};

    switch (role) {
    case 0:
        if (item->native)
            return item->native->title();
        if (item->android)
            return item->android->displayTitle();
        qWarning() << "No item data on OpenFileAgent";
        return QString();
    case 1:
        if (item->native)
            return item->native->iconId();
        if (item->android)
            return item->android->iconSource();
        qWarning() << "No item data on OpenFileAgent";
        return QString();
    default:
        return {};
    }
}

int OpenFileAgent::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 1;
}

QHash<int, QByteArray> OpenFileAgent::roleNames() const
{
    static const QHash<int, QByteArray> roles = {{0, "actionName"}, {1, "actionIcon"}};
    return roles;
}

QUrl OpenFileAgent::url() const
{
    return m_url;
}

QString OpenFileAgent::displayName() const
{
    if (m_url.isLocalFile())
        return QFileInfo(m_url.toLocalFile()).fileName();
    return m_url.toString();
}

bool OpenFileAgent::isFile() const
{
    return m_url.isLocalFile();
}

LauncherModel *OpenFileAgent::launcherModel() const
{
    auto *compositor = LipstickCompositor::instance();
    auto *model = qvariant_cast<LauncherModel *>(compositor->property("launcherModel"));
    if (!model)
        qWarning() << "OpenFileAgent unable to get launcher model";
    return model;
}

QList<LauncherItem *> OpenFileAgent::itemsForMimeType(const QString &mimeType) const
{
    if (auto *model = launcherModel())
        return model->itemsForMimeType(mimeType);
    return {};
}

void OpenFileAgent::checkMimeSupported(uint requestId, const QString &mimeType)
{
    if (mimeType.isEmpty()) {
        LipstickCompositor::instance()->respondSupportCheck(requestId, false);
        return;
    }

    auto *model = qvariant_cast<LauncherModel *>(LipstickCompositor::instance()->property("launcherModel"));
    if (model && !model->itemsForMimeType(mimeType).isEmpty()) {
        LipstickCompositor::instance()->respondSupportCheck(requestId, true);
        return;
    }

    m_appSupport.hasLaunchers(QString(), mimeType, requestId);
}

void OpenFileAgent::checkUrlSupported(uint requestId, const QUrl &url)
{
    const bool local = url.isLocalFile();
    if (!local && url.scheme().isEmpty()) {
        LipstickCompositor::instance()->respondSupportCheck(requestId, false);
        return;
    }

    const QString mimeType = local
            ? m_mimeDatabase.mimeTypeForFile(url.toLocalFile(), QMimeDatabase::MatchExtension).name()
            : QLatin1String("x-scheme-handler/") + url.scheme();

    bool supported = false;
    auto *model = qvariant_cast<LauncherModel *>(LipstickCompositor::instance()->property("launcherModel"));
    if (model) {
        const QString scheme = url.scheme();
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
            supported = !model->itemsForMimeType(QLatin1String("x-url-handler/") + url.host()).isEmpty();
    }

    if (!supported) {
        model = qvariant_cast<LauncherModel *>(LipstickCompositor::instance()->property("launcherModel"));
        supported = model && !model->itemsForMimeType(mimeType).isEmpty();
    }

    if (supported)
        LipstickCompositor::instance()->respondSupportCheck(requestId, true);
    else
        m_appSupport.hasLaunchers(url.toString(QUrl::FullyEncoded), local ? mimeType : QString(), requestId);
}

void OpenFileAgent::hasLaunchersResolved(uint requestId, bool hasLaunchers)
{
    LipstickCompositor::instance()->respondSupportCheck(requestId, hasLaunchers);
}

void OpenFileAgent::openUrl(const QUrl &url)
{
    const bool local = url.isLocalFile();
    const QFileInfo file(local ? QFileInfo(url.toLocalFile()) : QFileInfo());
    if (local && !file.exists()) {
        showOpenError(qtTrId("lipstick-jolla-home-la-file_not_found"));
        return;
    }
    if (local && file.size() == 0) {
        showOpenError(qtTrId("lipstick-jolla-home-la-file_is_empty"));
        return;
    }

    auto *model = qvariant_cast<LauncherModel *>(LipstickCompositor::instance()->property("launcherModel"));
    if (!model)
        return;

    const QString mimeType = local ? m_mimeDatabase.mimeTypeForUrl(url).name()
                                  : QLatin1String("x-scheme-handler/") + url.scheme();
    if (mimeType == QLatin1String("application/x-desktop")) {
        if (auto *item = model->itemInModel(file.absoluteFilePath())) {
            launch(Item{item, {}}, QStringList());
            return;
        }
    }

    m_pendingUrl = url;
    m_pendingType = mimeType;
    m_appSupport.resolveLaunchers(url.toString(QUrl::FullyEncoded), local ? mimeType : QString());
}

void OpenFileAgent::launchersResolved(const QList<AppSupportLauncherItem> &launchers)
{
    if (m_pendingUrl.isEmpty())
        return;

    const bool local = m_pendingUrl.isLocalFile();
    const QString scheme = m_pendingUrl.scheme();
    auto nativeHandlers = itemsForMimeType(m_pendingType);
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
        auto hostHandlers = itemsForMimeType(QLatin1String("x-url-handler/") + m_pendingUrl.host());
        if (!hostHandlers.isEmpty()) {
            nativeHandlers.swap(hostHandlers);
            for (auto *handler : hostHandlers) {
                if (!nativeHandlers.contains(handler))
                    nativeHandlers.append(handler);
            }
        }
    }

    struct Handlers : QList<Item *> {
        ~Handlers() { qDeleteAll(*this); }
    } handlers;
    auto append = [&handlers](std::unique_ptr<Item> item) {
        handlers.append(item.get());
        item.release();
    };
    for (auto *handler : nativeHandlers)
        append(std::unique_ptr<Item>(new Item{handler, {}}));
    for (const auto &handler : launchers)
        append(std::unique_ptr<Item>(new Item{{}, std::make_unique<AppSupportLauncherItem>(handler)}));

    if (handlers.isEmpty()) {
        if (local) {
            showOpenError(qtTrId("lipstick-jolla-home-la-file_type_not_supported").arg(m_pendingType));
        } else if (scheme == QLatin1String("geo")) {
            showOpenError(qtTrId("lipstick-jolla-home-la-geo_url_scheme_not_supported"));
        } else {
            showOpenError(qtTrId("lipstick-jolla-home-la-url_scheme_not_supported").arg(scheme));
        }
    } else if (handlers.size() == 1) {
        launch(*handlers.constFirst(), QStringList{m_pendingUrl.toString()});
    } else {
        showWindow(m_pendingUrl, handlers);
    }
    m_pendingUrl.clear();
    m_pendingType.clear();
}

[[gnu::noinline]]
void OpenFileAgent::showWindow(const QUrl &url, const QList<Item *> &handlers)
{
    const int oldCount = m_items.count();
    if (oldCount) {
        beginRemoveRows({}, 0, oldCount - 1);
        for (auto *item : std::as_const(m_items))
            delete item;
        m_items.clear();
        endRemoveRows();
    }

    beginInsertRows({}, 0, handlers.count() - 1);
    for (const auto *handler : handlers) {
        auto item = std::unique_ptr<Item>(new Item{handler->native, {}});
        if (handler->android)
            item->android = std::make_unique<AppSupportLauncherItem>(*handler->android);
        m_items.append(item.get());
        item.release();
    }
    endInsertRows();

    if (m_url != url) {
        m_url = url;
        emit urlChanged();
    }
    if (oldCount != handlers.count())
        emit countChanged();

    if (!m_window) {
        m_window = new HomeWindow;
        m_window->setGeometry(QRect(QPoint(0, 0), QGuiApplication::primaryScreen()->size()));
        m_window->setCategory("dialog");
        m_window->setWindowTitle("Open file");
        m_window->setContextProperty("openFileModel", this);
        m_window->setSource(QmlPath::to("launcher/OpenFileDialog.qml"));
        if (m_window->hasErrors()) {
            qWarning() << "Errors while loading OpenFileDialog.qml:" << m_window->errors();
            delete m_window;
            m_window = nullptr;
            return;
        }
        connect(m_window->rootObject(), SIGNAL(hidden()), this, SLOT(closeWindow()));
    }
    m_window->showFullScreen();
    m_window->rootObject()->setProperty("shouldBeVisible", true);
}

void OpenFileAgent::closeWindow()
{
    m_window->hide();
    if (m_window)
        delete std::exchange(m_window, nullptr);
    qDeleteAll(m_items);
    m_items.clear();
}

void OpenFileAgent::open(int index)
{
    const Item *item = m_items.value(index);
    if (!item)
        return;

    const QString url = m_url.toString();
    QStringList arguments;
    arguments.append(url);
    launch(*item, arguments);
}

void OpenFileAgent::launch(const Item &item, const QStringList &arguments)
{
    if (item.native) {
        auto *compositor = LipstickCompositor::instance();
        QMetaObject::invokeMethod(compositor, "launch",
                Q_ARG(QVariant, QVariant::fromValue(item.native.data())),
                Q_ARG(QVariant, QVariant::fromValue(arguments)));
    } else if (item.android) {
        auto *compositor = LipstickCompositor::instance();
        QMetaObject::invokeMethod(compositor, "invokeRemoteAction",
                Q_ARG(QVariant, QVariant::fromValue(item.android->launchAction(arguments).toString())),
                Q_ARG(QVariant, QVariant::fromValue(true)));
    }
}
