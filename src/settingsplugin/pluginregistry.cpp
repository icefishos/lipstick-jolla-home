#include "pluginregistry.h"
#include "logging.h"
#include "treeitem.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSet>
#include <QTranslator>

#include <MDConfItem>
#include <sailfishaccesscontrol.h>

#include <algorithm>
#include <unistd.h>

namespace {
const QString EntriesPath = QStringLiteral("/usr/share/jolla-settings/entries");
const QString MaskedSettingsKey = QStringLiteral("/apps/jolla-settings/maskedSettings");

PluginRegistry *registry = 0;

inline bool belongsToGroup(const QString &group)
{
    return sailfish_access_control_hasgroup(geteuid(), qPrintable(group));
}
}

TreeItem *PluginRegistry::getItem(const QStringList &path) const
{
    return m_root->getItem(path);
}

void PluginRegistry::loadTranslationCatalog(const QString &catalog)
{
    if (catalog.isEmpty())
        return;

    QString engineering = catalog + "_eng_en";
    if (!m_translators.contains(engineering)) {
        QTranslator *translator = new QTranslator(this);
        m_translators.insert(engineering, translator);
        translator->load(engineering, "/usr/share/translations/");
        QCoreApplication::installTranslator(translator);
    }

    if (!m_translators.contains(catalog)) {
        QTranslator *translator = new QTranslator(this);
        m_translators.insert(catalog, translator);
        translator->load(QLocale(), catalog, "-", "/usr/share/translations/");
        QCoreApplication::installTranslator(translator);
    }
}

void PluginRegistry::removeEntriesForFile(const QString &file)
{
    auto it = m_maskedFiles.begin();
    while (it != m_maskedFiles.end()) {
        if (it.value() == file)
            it = m_maskedFiles.erase(it);
        else
            ++it;
    }

    m_root->removeIf([file](const TreeItem *item) {
        QVariant from = item->data()["from_file"];
        // Left over from a removed entry, with nothing below it.
        if (from.isNull() && item->count() == 0)
            return true;
        return from.toString() == file && item->count() == 0;
    });
}

PluginRegistry::~PluginRegistry()
{
    delete m_root;
    for (QTranslator *translator : m_translators)
        QCoreApplication::removeTranslator(translator);
}

void PluginRegistry::addEntriesForFile(const QString &fileName)
{
    qCInfo(lcSettings) << Q_FUNC_INFO << "parsing" << fileName;

    QFile file(EntriesPath + "/" + fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCWarning(lcSettings) << "Can't read entries file" << fileName;
        return;
    }

    QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (document.isNull()) {
        qCWarning(lcSettings) << "Can't parse JSON file or file is empty:" << fileName;
        return;
    }
    if (!document.isObject()) {
        qCWarning(lcSettings) << "Registration file is in wrong format" << fileName;
        return;
    }

    QJsonObject object = document.object();
    QString group = object.value(QStringLiteral("required_group")).toString();
    if (!group.isEmpty() && !belongsToGroup(group)) {
        qCDebug(lcSettings) << geteuid() << "does not belong to group" << group;
        return;
    }
    group = object.value(QStringLiteral("disabled_group")).toString();
    if (!group.isEmpty() && belongsToGroup(group)) {
        qCDebug(lcSettings) << geteuid() << "disabled for belonging to group" << group;
        return;
    }

    loadTranslationCatalog(object.value("translation_catalog").toString());
    loadTranslationCatalog(object.value("complementary_translation_catalog").toString());

    QVariantList entries = object.toVariantMap()["entries"].toList();
    for (const QVariant &value : entries) {
        QVariantMap entry = value.toMap();
        if (!entry.contains("path")) {
            qCWarning(lcSettings) << "Mandatory field \"path\" missing in entry on file" << fileName;
            continue;
        }

        QString path = entry["path"].toString();
        if (m_maskedPaths.contains(path)) {
            m_maskedFiles.insert(path, fileName);
        } else {
            entry.insert("from_file", fileName);
            m_root->addItem(path.split("/", QString::SkipEmptyParts), entry);
        }
    }
}

void PluginRegistry::maskedSettingsChanged()
{
    QStringList masked = m_maskedConf->value().toStringList();
    QSet<QString> files;

    for (auto it = m_maskedFiles.begin(); it != m_maskedFiles.end(); ++it) {
        if (!masked.contains(it.key()))
            files.insert(it.value());
    }

    for (const QString &path : masked) {
        if (!m_maskedPaths.contains(path)) {
            TreeItem *item = m_root->getItem(path.split("/", QString::SkipEmptyParts));
            if (item)
                files.insert(item->data()["from_file"].toString());
        }
    }

    m_maskedPaths = masked;

    if (!files.isEmpty()) {
        for (const QString &file : files) {
            removeEntriesForFile(file);
            addEntriesForFile(file);
        }
        emit contentChanged();
    }
}

void PluginRegistry::monitoredDirectoryChanged()
{
    QDir dir(EntriesPath);
    dir.setFilter(QDir::Files);
    QFileInfoList entries = dir.entryInfoList();
    bool changed = false;

    for (const QString &file : m_files) {
        auto it = std::find_if(entries.begin(), entries.end(),
                               [file](QFileInfo info) { return info.fileName() == file; });
        if (it == entries.end()) {
            removeEntriesForFile(file);
            m_files.removeOne(file);
            changed = true;
        }
    }

    for (const QFileInfo &info : entries) {
        if (info.fileName().endsWith(".json") && !m_files.contains(info.fileName())) {
            m_files.append(info.fileName());
            addEntriesForFile(info.fileName());
            changed = true;
        }
    }

    if (changed)
        emit contentChanged();

    if (lcSettings().isInfoEnabled())
        m_root->dump(0);
}

PluginRegistry::PluginRegistry(QObject *parent)
    : QObject(parent)
    , m_watcher(new QFileSystemWatcher(this))
    , m_root(new TreeItem(QString(), QVariantMap()))
    , m_maskedConf(new MDConfItem(MaskedSettingsKey, this))
{
    m_maskedPaths = m_maskedConf->value().toStringList();
    connect(m_maskedConf, SIGNAL(valueChanged()), this, SLOT(maskedSettingsChanged()));

    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(2000);
    connect(&m_updateTimer, SIGNAL(timeout()), this, SLOT(monitoredDirectoryChanged()));

    m_watcher->addPath(EntriesPath);
    monitoredDirectoryChanged();
    connect(m_watcher, SIGNAL(directoryChanged(QString)), &m_updateTimer, SLOT(start()));
}

PluginRegistry *PluginRegistry::instance()
{
    if (!registry)
        registry = new PluginRegistry;
    return registry;
}
