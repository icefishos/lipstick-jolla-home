#ifndef PLUGINREGISTRY_H
#define PLUGINREGISTRY_H

#include <QHash>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>

QT_BEGIN_NAMESPACE
class QFileSystemWatcher;
class QTranslator;
QT_END_NAMESPACE

class MDConfItem;
class TreeItem;

class Q_DECL_EXPORT PluginRegistry : public QObject
{
    Q_OBJECT
public:
    static PluginRegistry *instance();
    ~PluginRegistry();

    TreeItem *getItem(const QStringList &path) const;

signals:
    void contentChanged();

private slots:
    void monitoredDirectoryChanged();
    void maskedSettingsChanged();

private:
    explicit PluginRegistry(QObject *parent = 0);

    void loadTranslationCatalog(const QString &catalog);
    void addEntriesForFile(const QString &file);
    void removeEntriesForFile(const QString &file);

    QStringList m_files;
    QFileSystemWatcher *m_watcher;
    TreeItem *m_root;
    QHash<QString, QTranslator *> m_translators;
    MDConfItem *m_maskedConf;
    QStringList m_maskedPaths;
    // Setting path to the entry file that has it.
    QMap<QString, QString> m_maskedFiles;
    QTimer m_updateTimer;
};

#endif
