// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>

class HomeWindow;

class LauncherView : public QObject
{
    Q_OBJECT

public:
    explicit LauncherView(QObject *parent = nullptr);
    ~LauncherView() override;

private:
    HomeWindow *m_window;
};
