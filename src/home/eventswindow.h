// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QSet>

class HomeWindow;

class EventsWindow : public QObject
{
    Q_OBJECT

public:
    explicit EventsWindow(QObject *parent = nullptr);
    ~EventsWindow() override = default;

    Q_INVOKABLE void loadTranslations(const QString &sourceName);
    Q_INVOKABLE void show();
    Q_INVOKABLE void close();
    Q_INVOKABLE void lower();
    Q_INVOKABLE void raise();

private:
    HomeWindow *m_window;
    QSet<QString> m_loadedTranslations;
};
