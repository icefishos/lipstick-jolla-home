// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>

class HomeWindow;

class TopMenuWindow : public QObject
{
    Q_OBJECT

public:
    explicit TopMenuWindow(QObject *parent = nullptr);
    ~TopMenuWindow() override = default;

private slots:
    void powerButton(const QString &button);

public:
    Q_INVOKABLE void show();
    Q_INVOKABLE void close();
    Q_INVOKABLE void lower();
    Q_INVOKABLE void raise();

private:
    HomeWindow *m_window;
};
