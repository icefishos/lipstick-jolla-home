#ifndef TREEITEM_H
#define TREEITEM_H

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class TreeItem : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString type READ type CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString shortTitle READ shortTitle CONSTANT)
    Q_PROPERTY(QString icon READ icon CONSTANT)
public:
    typedef std::function<bool(const TreeItem *, const TreeItem *)> LessThan;
    typedef std::function<bool(const TreeItem *)> Filter;

    TreeItem(const QString &name, const QVariantMap &data);
    ~TreeItem();

    QString name() const;
    QString type() const;
    QString title() const;
    QString shortTitle() const;
    QString icon() const;

    Q_INVOKABLE int count(int depth = 1) const;
    Q_INVOKABLE QStringList location(const TreeItem *top = 0) const;
    Q_INVOKABLE QVariantMap data() const;

    int depth(const TreeItem *top = 0) const;
    TreeItem *parentItem() const;

    bool operator==(const TreeItem &other) const;
    bool operator!=(const TreeItem &other) const;

    TreeItem *getItem(const QStringList &path) const;
    TreeItem *addItem(const QStringList &path, const QVariantMap &data);
    void removeIf(Filter predicate);
    QList<TreeItem *> find(LessThan lessThan, Filter filter, int depth) const;
    QList<TreeItem *> find(LessThan lessThan, int depth) const;
    void dump(int depth) const;

private:
    void addChild(TreeItem *item);
    void setData(const QVariantMap &data);
    QString translated(const QString &idKey, const QString &textKey) const;

    QString m_name;
    QHash<QString, TreeItem *> m_children;
    QVariantMap m_data;
    TreeItem *m_parent;
    QString m_reserved;
};

#endif
