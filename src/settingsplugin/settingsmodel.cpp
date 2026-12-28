#include "settingsmodel.h"
#include "logging.h"
#include "pluginregistry.h"
#include "treeitem.h"

#include <QDebug>
#include <QQmlEngine>

SettingsModel::SettingsModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_depth(0)
    , m_registry(0)
    , m_root(0)
{
    m_registry = PluginRegistry::instance();
    connect(m_registry, &PluginRegistry::contentChanged, this, &SettingsModel::updateItems);
    connect(this, &SettingsModel::modelChanged, this, &SettingsModel::updateItems);
}

QStringList SettingsModel::path() const
{
    return m_path;
}

void SettingsModel::setPath(const QStringList &path)
{
    if (m_path != path) {
        m_path = path;
        emit modelChanged();
    }
}

int SettingsModel::depth() const
{
    return m_depth;
}

void SettingsModel::setDepth(int depth)
{
    if (m_depth == depth)
        return;
    m_depth = depth;
    emit modelChanged();
}

int SettingsModel::count() const
{
    return rowCount();
}

int SettingsModel::rowCount(const QModelIndex &) const
{
    return m_items.count();
}

QVariant SettingsModel::data(const QModelIndex &index, int role) const
{
    if (index.row() >= 0 && index.row() < m_items.count()) {
        TreeItem *item = m_items.at(index.row());
        switch (role) {
        case ObjectRole:
            return QVariant::fromValue<QObject *>(item);
        case DepthRole:
            return item->depth(m_root);
        case CategoryRole: {
            TreeItem *parent = item->parentItem();
            if (parent) {
                QString title = parent->title();
                return title;
            }
            return QString();
        }
        }
    }
    return QVariant();
}

QObject *SettingsModel::objectAt(int index) const
{
    // Accepts one index too many, as the original does.
    if (index < 0 || index > m_items.count())
        return 0;
    TreeItem *item = m_items.at(index);
    QQmlEngine::setObjectOwnership(item, QQmlEngine::CppOwnership);
    return item;
}

QObject *SettingsModel::objectForPath(const QString &path) const
{
    if (!m_root) {
        qCWarning(lcSettings) << "Cannot resolve object for a path without valid tree";
        return 0;
    }
    QStringList parts = path.split('/');
    TreeItem *item = m_root->getItem(parts);
    if (item)
        QQmlEngine::setObjectOwnership(item, QQmlEngine::CppOwnership);
    return item;
}

void SettingsModel::updateItems()
{
    QList<TreeItem *> items;
    m_root = m_registry->getItem(m_path);
    if (m_root) {
        items = m_root->find([](const TreeItem *a, const TreeItem *b) {
            const int first = a->data().value("order").isNull() ? 100 : a->data().value("order").toInt();
            const int second = b->data().value("order").isNull() ? 100 : b->data().value("order").toInt();
            return first < second;
        }, [this](const TreeItem *item) {
            return item->depth(m_root) == m_depth;
        }, m_depth);
    }

    for (TreeItem *item : items)
        connect(item, &QObject::destroyed, this, &SettingsModel::removeDestroyedItem, Qt::UniqueConnection);

    beginResetModel();
    m_items = items;
    endResetModel();
    emit countChanged();
}

void SettingsModel::removeDestroyedItem()
{
    const int index = m_items.indexOf(static_cast<TreeItem *>(sender()));
    if (index >= 0) {
        beginRemoveRows(QModelIndex(), index, index);
        m_items.removeAt(index);
        endRemoveRows();
        emit countChanged();
    }
}

QHash<int, QByteArray> SettingsModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[ObjectRole] = "object";
    roles[DepthRole] = "depth";
    roles[CategoryRole] = "category";
    return roles;
}
