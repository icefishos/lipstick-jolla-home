#ifndef SETTINGSMODEL_H
#define SETTINGSMODEL_H

#include <QAbstractListModel>
#include <QStringList>

class PluginRegistry;
class TreeItem;

class SettingsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QStringList path READ path WRITE setPath NOTIFY modelChanged)
    Q_PROPERTY(int depth READ depth WRITE setDepth NOTIFY modelChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Role {
        ObjectRole = Qt::UserRole + 1,
        DepthRole,
        CategoryRole
    };

    explicit SettingsModel(QObject *parent = 0);

    QStringList path() const;
    int depth() const;
    int count() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE QObject *objectAt(int index) const;
    Q_INVOKABLE QObject *objectForPath(const QString &path) const;

public slots:
    void setPath(const QStringList &path);
    void setDepth(int depth);

signals:
    void modelChanged();
    void countChanged();

private slots:
    void updateItems();
    void removeDestroyedItem();

private:
    int m_depth;
    QStringList m_path;
    PluginRegistry *m_registry;
    TreeItem *m_root;
    QList<TreeItem *> m_items;
};

#endif
