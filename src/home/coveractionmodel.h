// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QUrl>

class QWaylandSurface;

class CoverActionModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool background READ background NOTIFY backgroundChanged)

public:
    explicit CoverActionModel(QObject *parent = nullptr);
    ~CoverActionModel() override;

    int window() const;
    void setWindow(int window);
    int count() const;
    bool background() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void trigger(int id);

signals:
    void windowChanged();
    void backgroundChanged();
    void countChanged();

public slots:
    void update();

private slots:
    void surfacePropertyChanged(const QString &);

private:
    struct Action {
        Action(const QString &service, const QString &method, int argument, const QUrl &icon);

        QString serviceName;
        QString methodName;
        int argumentValue;

        QString service() const;
        QString method() const;
        int argument() const;
        QUrl iconUrl;

        QUrl iconSource() const;
    };

    int m_window;
    QPointer<QWaylandSurface> m_surface;
    QList<Action> m_actions;
    bool m_background;
};
