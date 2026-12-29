// SPDX-License-Identifier: LGPL-2.1-only

#include "coveractionmodel.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDebug>
#include <QLoggingCategory>
#include <QQmlInfo>
#include <QWaylandSurface>
#include <lipstickcompositor.h>
#include <lipstickcompositorwindow.h>

Q_DECLARE_LOGGING_CATEGORY(lipstickLog)

namespace {

__attribute__((noinline)) void logCoverActionError(const QObject *object,
                                                const QString &function,
                                                const QString &message,
                                                const QString &value)
{
    if (value.isEmpty())
        qmlInfo(object) << message << " (" << function << ")";
    else
        qmlInfo(object) << message << " " << value << " (" << function << ")";
}

}

__attribute__((noinline)) CoverActionModel::Action::Action(
    const QString &service, const QString &method, int argument, const QUrl &icon)
    : serviceName(service), methodName(method), argumentValue(argument), iconUrl(icon)
{
}

__attribute__((noinline)) QString CoverActionModel::Action::service() const
{
    return serviceName;
}

__attribute__((noinline)) QString CoverActionModel::Action::method() const
{
    return methodName;
}

__attribute__((noinline)) int CoverActionModel::Action::argument() const
{
    return argumentValue;
}

__attribute__((noinline)) QUrl CoverActionModel::Action::iconSource() const
{
    return iconUrl;
}

CoverActionModel::CoverActionModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_window(0)
    , m_background(false)
{
}

CoverActionModel::~CoverActionModel() = default;

int CoverActionModel::rowCount(const QModelIndex &) const
{
    return m_actions.size();
}

QVariant CoverActionModel::data(const QModelIndex &index, int role) const
{
    const int row = index.row();
    if (row >= 0 && row < m_actions.size()) {
        if (role == Qt::UserRole + 1)
            return m_actions.at(row).iconSource();
        if (role == Qt::UserRole + 2)
            return row;
    }
    return QVariant();
}

int CoverActionModel::window() const
{
    return m_window;
}

int CoverActionModel::count() const
{
    return m_actions.size();
}

bool CoverActionModel::background() const
{
    return m_background;
}

QHash<int, QByteArray> CoverActionModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[Qt::UserRole + 1] = "iconSource";
    roles[Qt::UserRole + 2] = "id";
    return roles;
}

// The shipped trigger aligns its literal pool to eight bytes.
[[gnu::aligned(8)]]
void CoverActionModel::trigger(int id)
{
    if (id < 0 || id >= m_actions.size())
        return;

    const Action action = m_actions.at(id);
    QString path = action.service();
    path.replace(".", "/");
    path.remove(QLatin1Char('-'));
    path.prepend("/");
    qCDebug(lipstickLog) << QString("About to call %1 %2 %3").arg(action.service()).arg(action.method()).arg(action.argument());

    QDBusMessage message = QDBusMessage::createMethodCall(action.service(), path, "", action.method());
    message.setArguments(QList<QVariant>() << QVariant(action.argument()));
    QDBusConnection::sessionBus().asyncCall(message);
}

void CoverActionModel::update()
{
    beginResetModel();
    qCDebug(lipstickLog) << "Clearing model";
    const int previousCount = m_actions.count();
    m_actions.clear();

    if (m_surface) {
        const QVariant value = m_surface->windowProperties().value("_APP_COVER_ACTION");
        const QStringList fields = value.toString().split("\n");
        if (fields.size() > 4 && (fields.size() - 1) % 4 == 0) {
            for (int i = 0; i < (fields.size() - 1) / 4; ++i) {
                const int offset = 4 * i;
                const int argument = QString(fields.at(offset + 2)).toInt();
                const Action action(fields.at(offset), fields.at(offset + 1), argument,
                                    QUrl(fields.at(offset + 3)));
                m_actions.append(action);
                qCDebug(lipstickLog) << QString("Added action: %1 %2").arg(m_actions.count() - 1).arg(action.iconSource().toString());
            }
            const bool background = QVariant(fields.last()).toBool();
            if (m_background != background) {
                m_background = background;
                emit backgroundChanged();
            }
        } else {
            logCoverActionError(this, Q_FUNC_INFO, "Bad action:", value.toString());
        }
    }

    if (previousCount != m_actions.count())
        emit countChanged();
    endResetModel();
}

void CoverActionModel::surfacePropertyChanged(const QString &name)
{
    if (name == QLatin1String("_APP_COVER_ACTION"))
        update();
}

void CoverActionModel::setWindow(int window)
{
    if (m_window == window)
        return;

    m_window = window;
    if (m_surface) {
        disconnect(m_surface, SIGNAL(windowPropertyChanged(QString,QVariant)),
                   this, SLOT(surfacePropertyChanged(QString)));
    }

    LipstickCompositor *compositor = LipstickCompositor::instance();
    if (!compositor)
        qWarning("CoverActionModel: No compositor present");

    auto *item = compositor && m_window
        ? qobject_cast<LipstickCompositorWindow *>(compositor->windowForId(m_window))
        : nullptr;

    m_surface = item ? item->surface() : nullptr;
    if (m_surface) {
        connect(m_surface, SIGNAL(windowPropertyChanged(QString,QVariant)),
                this, SLOT(surfacePropertyChanged(QString)), Qt::QueuedConnection);
        connect(m_surface, SIGNAL(destroyed()), this, SLOT(update()));
    }
    emit windowChanged();
    update();
}
