#pragma once

#include "appsupportdbusclient.h"

#include <QAbstractItemModel>
#include <QMimeDatabase>
#include <QPointer>
#include <QUrl>
#include <QVector>

#include <memory>

class HomeWindow;
class LauncherItem;
class LauncherModel;

class OpenFileAgent : public QAbstractItemModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QUrl url READ url NOTIFY urlChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY urlChanged)
    Q_PROPERTY(bool isFile READ isFile NOTIFY urlChanged)

public:
    explicit OpenFileAgent(QObject *parent);
    ~OpenFileAgent() override;

    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QUrl url() const;
    QString displayName() const;
    bool isFile() const;

signals:
    void urlChanged();
    void countChanged();

public:
    Q_INVOKABLE void open(int index);

private slots:
    void closeWindow();

private:
    LauncherModel *launcherModel() const;
    QList<LauncherItem *> itemsForMimeType(const QString &mimeType) const;
    QList<LauncherItem *> itemsForUrl(const QUrl &url) const;
    void openUrl(const QUrl &url);
    void launchersResolved(const QList<AppSupportLauncherItem> &launchers);
    void hasLaunchersResolved(uint requestId, bool hasLaunchers);
    void checkMimeSupported(uint requestId, const QString &mimeType);
    void checkUrlSupported(uint requestId, const QUrl &url);

    struct Item {
        QPointer<LauncherItem> native;
        std::unique_ptr<const AppSupportLauncherItem> android;
    };

    static void launch(const Item &item, const QStringList &arguments);

    void showWindow(const QUrl &url, const QList<Item *> &handlers);

    QVector<Item *> m_items;
    QUrl m_url;
    QUrl m_pendingUrl;
    QString m_pendingType;
    QMimeDatabase m_mimeDatabase;
    HomeWindow *m_window = nullptr;
    AppSupportDBusClient m_appSupport;
};
