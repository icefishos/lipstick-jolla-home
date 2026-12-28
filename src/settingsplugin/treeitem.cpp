#include "treeitem.h"
#include "logging.h"

#include <QDebug>
#include <qqml.h>

#include <algorithm>

namespace {
const QString DefaultType = QStringLiteral("section");

inline QString stringValue(const QVariantMap &data, const QString &key)
{
    QVariant value = data.value(key);
    return value.toString();
}
}

QString TreeItem::name() const
{
    return m_name;
}

QString TreeItem::type() const
{
    if (m_data.value("type").isNull())
        return DefaultType;
    return m_data.value("type").toString();
}

QString TreeItem::icon() const
{
    return stringValue(m_data, "icon");
}

int TreeItem::count(int depth) const
{
    if (depth == 0)
        return 0;

    int result = m_children.count();
    if (depth != 1) {
        for (const TreeItem *child : m_children)
            result += child->count(depth - 1);
    }
    return result;
}

int TreeItem::depth(const TreeItem *top) const
{
    if (this == top)
        return 0;
    return m_parent ? m_parent->depth(top) + 1 : 1;
}

TreeItem *TreeItem::parentItem() const
{
    return m_parent;
}

QString TreeItem::translated(const QString &idKey, const QString &textKey) const
{
    QString id = stringValue(m_data, idKey);
    if (!id.isEmpty()) {
        QString text = qtTrId(qPrintable(id));
        if (text != id)
            return text;
    }
    return stringValue(m_data, textKey);
}

QString TreeItem::title() const
{
    QString text = translated(QStringLiteral("translation_id"), QStringLiteral("title"));
    if (!text.isEmpty())
        return text;
    return QString("!!") + name();
}

QString TreeItem::shortTitle() const
{
    return translated(QStringLiteral("translation_id_short"), QStringLiteral("title_short"));
}

QStringList TreeItem::location(const TreeItem *top) const
{
    if (this == top || !m_parent)
        return QStringList();
    QStringList result = m_parent->location(top);
    result.append(m_name);
    return result;
}

bool TreeItem::operator==(const TreeItem &other) const
{
    return location().join('/') == other.location().join('/');
}

bool TreeItem::operator!=(const TreeItem &other) const
{
    return !(*this == other);
}

QVariantMap TreeItem::data() const
{
    return m_data;
}

TreeItem::TreeItem(const QString &name, const QVariantMap &data)
    : m_name(name)
    , m_data(data)
    , m_parent(0)
{
}

TreeItem *TreeItem::getItem(const QStringList &path) const
{
    if (path.isEmpty())
        return 0;

    QString key = path.first();
    qCInfo(lcSettings) << "lookup item path:" << path << "" << "child keys:" << m_children.keys();
    if (m_children.contains(key))
        return m_children.value(key)->getItem(path.mid(1));
    return 0;
}

TreeItem::~TreeItem()
{
    qDeleteAll(m_children);
}

void TreeItem::setData(const QVariantMap &data)
{
    m_data = data;
}

void TreeItem::dump(int depth) const
{
    for (const QString &key : m_children.keys()) {
        qCInfo(lcSettings) << depth << "key:" << key << "data:" << m_children.value(key)->data()["from_file"];
        m_children.value(key)->dump(depth + 1);
    }
}

void TreeItem::removeIf(Filter predicate)
{
    for (const QString &key : m_children.keys()) {
        TreeItem *child = m_children.value(key);
        child->removeIf(predicate);
        if (predicate(child)) {
            m_children.remove(key);
            delete child;
        }
    }
}

void TreeItem::addChild(TreeItem *item)
{
    item->m_parent = this;
    m_children.insert(item->name(), item);
}

TreeItem *TreeItem::addItem(const QStringList &path, const QVariantMap &data)
{
    if (path.isEmpty()) {
        m_data = data;
        return this;
    }

    QString key = path.first();
    QStringList rest = path.mid(1);
    if (m_children.contains(key))
        return m_children.value(key)->addItem(rest, data);

    if (rest.isEmpty()) {
        TreeItem *item = new TreeItem(key, data);
        addChild(item);
        return item;
    }
    TreeItem *item = new TreeItem(key, QVariantMap());
    addChild(item);
    return item->addItem(rest, data);
}

QList<TreeItem *> TreeItem::find(LessThan lessThan, Filter filter, int depth) const
{
    QList<TreeItem *> result;
    if (depth != 0) {
        QList<TreeItem *> children = m_children.values();
        std::sort(children.begin(), children.end(), lessThan);
        for (TreeItem *child : children) {
            if (filter(child))
                result.append(child);
            result += child->find(lessThan, filter, depth - 1);
        }
    }
    return result;
}

QList<TreeItem *> TreeItem::find(LessThan lessThan, int depth) const
{
    return find(lessThan, [](const TreeItem *) { return true; }, depth);
}
